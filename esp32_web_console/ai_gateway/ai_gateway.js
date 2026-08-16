const http = require('node:http');
const dgram = require('node:dgram');

const HOST = process.env.AI_GATEWAY_HOST || '0.0.0.0';
const PORT = Number(process.env.AI_GATEWAY_PORT || 8788);
const DASHSCOPE_WORKSPACE_ID = process.env.DASHSCOPE_WORKSPACE_ID || '';
const DEFAULT_QWEN_CHAT_URL = DASHSCOPE_WORKSPACE_ID
  ? `https://${DASHSCOPE_WORKSPACE_ID}.cn-beijing.maas.aliyuncs.com/compatible-mode/v1/chat/completions`
  : 'https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions';
const CHAT_URL = process.env.AI_CHAT_URL || DEFAULT_QWEN_CHAT_URL;
const ENDPOINT_MODE = process.env.AI_CHAT_URL
  ? 'api_host'
  : (DASHSCOPE_WORKSPACE_ID ? 'workspace' : 'legacy_compatible');
const API_KEY = process.env.DASHSCOPE_API_KEY || process.env.AI_API_KEY || '';
const MODEL = process.env.AI_MODEL || 'qwen-plus';
const GATEWAY_TOKEN = process.env.AI_GATEWAY_TOKEN || '';
const REQUEST_TIMEOUT_MS = 15000;
const MAX_BODY_BYTES = 8192;
const DISCOVERY_PORT = Number(process.env.AI_DISCOVERY_PORT || 8789);
const DISCOVERY_QUERY = 'PLANT_AI_DISCOVER_V1';
const DISCOVERY_REPLY = 'PLANT_AI_GATEWAY_V1';

function sendJson(response, status, body) {
  const payload = JSON.stringify(body);
  response.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Content-Length': Buffer.byteLength(payload),
    'Cache-Control': 'no-store',
    'Access-Control-Allow-Origin': '*',
    'Access-Control-Allow-Headers': 'Content-Type, X-Gateway-Token',
    'Access-Control-Allow-Methods': 'GET, POST, OPTIONS'
  });
  response.end(payload);
}

function readJson(request) {
  return new Promise((resolve, reject) => {
    let body = '';
    let bytes = 0;

    request.on('data', (chunk) => {
      bytes += chunk.length;
      if (bytes > MAX_BODY_BYTES) {
        reject(new Error('request body too large'));
        request.destroy();
        return;
      }
      body += chunk;
    });

    request.on('end', () => {
      try {
        resolve(JSON.parse(body || '{}'));
      } catch {
        reject(new Error('invalid JSON body'));
      }
    });
    request.on('error', reject);
  });
}

function optionalNumber(value, min, max) {
  if (value === null || value === undefined || value === '') return null;
  const number = Number(value);
  if (!Number.isFinite(number) || number < min || number > max) return null;
  return number;
}

function normalizeSensors(body) {
  return {
    plant: typeof body.plant === 'string' ? body.plant.trim().slice(0, 40) : '未指定植物',
    soil: optionalNumber(body.soil, 0, 100),
    temp: optionalNumber(body.temp, -30, 80),
    humidity: optionalNumber(body.humidity, 0, 100),
    lux: optionalNumber(body.lux, 0, 200000)
  };
}

function localDiagnosis(sensors) {
  const issues = [];
  const actions = [];
  const evidence = [];

  if (sensors.soil !== null) {
    evidence.push(`土壤湿度 ${Math.round(sensors.soil)}%`);
    if (sensors.soil < 30) {
      issues.push({ level: 'critical', title: '根区明显缺水' });
      actions.push('分次少量补水，并在 5 分钟后观察湿度回升');
    } else if (sensors.soil < 45) {
      issues.push({ level: 'warning', title: '土壤湿度偏低' });
      actions.push('少量补水，避免一次浇水过多');
    } else if (sensors.soil > 75) {
      issues.push({ level: 'warning', title: '土壤湿度偏高' });
      actions.push('暂停浇水并加强通风，避免根区长期积水');
    }
  }

  if (sensors.temp !== null) {
    evidence.push(`空气温度 ${sensors.temp.toFixed(1)}°C`);
    if (sensors.temp > 35) {
      issues.push({ level: 'critical', title: '环境温度过高' });
      actions.push('移至阴凉通风位置，避免正午强光直射');
    } else if (sensors.temp < 15) {
      issues.push({ level: 'warning', title: '环境温度偏低' });
      actions.push('提高环境温度并远离冷风口');
    }
  }

  if (sensors.humidity !== null) {
    evidence.push(`空气湿度 ${Math.round(sensors.humidity)}%`);
    if (sensors.humidity < 35) {
      issues.push({ level: 'warning', title: '空气较干燥' });
      actions.push('适当提高环境湿度，并保持空气流通');
    } else if (sensors.humidity > 85) {
      issues.push({ level: 'warning', title: '空气湿度过高' });
      actions.push('加强通风，留意叶片霉斑和病害迹象');
    }
  }

  if (sensors.lux !== null) {
    evidence.push(`环境光照 ${Math.round(sensors.lux)} lx`);
    if (sensors.lux < 300) {
      issues.push({ level: 'warning', title: '当前光照不足' });
      actions.push('逐步增加补光时间，避免突然暴晒');
    }
  }

  const available = [sensors.soil, sensors.temp, sensors.humidity, sensors.lux]
    .filter((value) => value !== null).length;
  const critical = issues.find((issue) => issue.level === 'critical');
  const warning = issues.find((issue) => issue.level === 'warning');
  const topIssue = critical || warning;

  return {
    level: topIssue?.level || 'normal',
    title: topIssue?.title || (available ? '当前环境总体适宜' : '等待传感器数据'),
    summary: available
      ? `已根据 ${available} 项实时环境数据完成综合判断。${issues.length ? `共发现 ${issues.length} 项需要关注。` : '暂未发现明显异常。'}`
      : '尚未收到有效传感器数据，暂时无法形成诊断。',
    actions: actions.length ? [...new Set(actions)].slice(0, 4) : ['维持当前养护策略并持续观察趋势'],
    evidence: evidence.slice(0, 4),
    confidence: available ? Math.min(55 + available * 10, 95) : 20
  };
}

function cleanText(value, maxLength) {
  return typeof value === 'string' ? value.trim().slice(0, maxLength) : '';
}

function normalizeCloudDiagnosis(value, fallback) {
  const allowedLevels = new Set(['normal', 'warning', 'critical']);
  const level = allowedLevels.has(value?.level) ? value.level : fallback.level;
  const actions = Array.isArray(value?.actions)
    ? value.actions.map((item) => cleanText(item, 100)).filter(Boolean).slice(0, 4)
    : fallback.actions;
  const evidence = Array.isArray(value?.evidence)
    ? value.evidence.map((item) => cleanText(item, 100)).filter(Boolean).slice(0, 4)
    : fallback.evidence;
  const confidence = Number(value?.confidence);

  return {
    level,
    title: cleanText(value?.title, 50) || fallback.title,
    summary: cleanText(value?.summary, 220) || fallback.summary,
    actions: actions.length ? actions : fallback.actions,
    evidence: evidence.length ? evidence : fallback.evidence,
    confidence: Number.isFinite(confidence)
      ? Math.max(0, Math.min(100, Math.round(confidence)))
      : fallback.confidence
  };
}

function extractJson(text) {
  const trimmed = text.trim().replace(/^```(?:json)?\s*/i, '').replace(/\s*```$/, '');
  const start = trimmed.indexOf('{');
  const end = trimmed.lastIndexOf('}');
  if (start < 0 || end <= start) throw new Error('cloud response does not contain JSON');
  return JSON.parse(trimmed.slice(start, end + 1));
}

async function cloudDiagnosis(sensors, fallback) {
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), REQUEST_TIMEOUT_MS);
  const prompt = [
    '请根据以下实时传感器数据进行植物养护诊断。',
    '只分析给出的数据，不虚构病害、植物品种或未提供的现象。',
    '返回一个 JSON 对象，字段必须为：',
    'level(normal|warning|critical), title, summary, actions(string[]), evidence(string[]), confidence(0-100)。',
    `传感器数据：${JSON.stringify(sensors)}`,
    `本地规则基线：${JSON.stringify(fallback)}`
  ].join('\n');

  try {
    const response = await fetch(CHAT_URL, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        Authorization: `Bearer ${API_KEY}`
      },
      body: JSON.stringify({
        model: MODEL,
        messages: [
          {
            role: 'system',
            content: '你是谨慎的植物环境诊断助手。输出必须是有效 JSON，不提供农药剂量或危险操作。'
          },
          { role: 'user', content: prompt }
        ],
        temperature: 0.2
      }),
      signal: controller.signal
    });

    if (!response.ok) {
      const errorText = (await response.text()).slice(0, 300);
      throw new Error(`cloud HTTP ${response.status}: ${errorText}`);
    }

    const result = await response.json();
    const content = result?.choices?.[0]?.message?.content;
    if (typeof content !== 'string') throw new Error('cloud response content is missing');
    return normalizeCloudDiagnosis(extractJson(content), fallback);
  } finally {
    clearTimeout(timeout);
  }
}

function cloudConfigured() {
  return Boolean(CHAT_URL && API_KEY && MODEL);
}

function authorized(request) {
  return !GATEWAY_TOKEN || request.headers['x-gateway-token'] === GATEWAY_TOKEN;
}

const server = http.createServer(async (request, response) => {
  if (request.method === 'OPTIONS') {
    sendJson(response, 204, {});
    return;
  }

  if (request.url === '/health' && request.method === 'GET') {
    sendJson(response, 200, {
      ok: true,
      service: 'ai-plant-doctor-gateway',
      provider: 'qwen',
      cloud_configured: cloudConfigured(),
      mode: cloudConfigured() ? 'cloud_ready' : 'local_fallback',
      model: MODEL,
      endpoint_mode: ENDPOINT_MODE
    });
    return;
  }

  if (request.url === '/api/diagnose' && request.method === 'POST') {
    if (!authorized(request)) {
      sendJson(response, 401, { ok: false, error: 'unauthorized' });
      return;
    }

    try {
      const sensors = normalizeSensors(await readJson(request));
      const fallback = localDiagnosis(sensors);

      if (!cloudConfigured()) {
        sendJson(response, 200, {
          ok: true,
          source: 'local_rules',
          degraded: false,
          diagnosis: fallback
        });
        return;
      }

      try {
        const diagnosis = await cloudDiagnosis(sensors, fallback);
        sendJson(response, 200, {
          ok: true,
          source: 'cloud_ai',
          degraded: false,
          model: MODEL,
          diagnosis
        });
      } catch (error) {
        console.error(`[cloud] ${error.message}`);
        sendJson(response, 200, {
          ok: true,
          source: 'local_rules',
          degraded: true,
          warning: 'cloud AI unavailable; local diagnosis used',
          diagnosis: fallback
        });
      }
    } catch (error) {
      sendJson(response, 400, { ok: false, error: error.message });
    }
    return;
  }

  sendJson(response, 404, { ok: false, error: 'not found' });
});

const discoveryServer = dgram.createSocket('udp4');

discoveryServer.on('message', (message, remote) => {
  if (message.toString('utf8').trim() !== DISCOVERY_QUERY) return;

  const mode = cloudConfigured() ? 'cloud_ready' : 'local_fallback';
  const reply = Buffer.from(`${DISCOVERY_REPLY}|${PORT}|${mode}`, 'utf8');
  discoveryServer.send(reply, remote.port, remote.address);
});

discoveryServer.on('error', (error) => {
  console.error(`[discovery] ${error.message}`);
});

discoveryServer.bind(DISCOVERY_PORT, HOST, () => {
  console.log(`Discovery: udp://${HOST}:${DISCOVERY_PORT}`);
});

server.listen(PORT, HOST, () => {
  console.log(`AI gateway: http://${HOST}:${PORT}`);
  console.log(`Provider: Qwen (${MODEL})`);
  console.log(`Mode: ${cloudConfigured() ? 'cloud ready' : 'local fallback'}`);
});
