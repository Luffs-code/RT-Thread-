const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');

const port = Number(process.argv[2] || 8765);
const root = __dirname;
let ackToken = '';
let ackOk = true;
let ackCode = '';
let mockMode = 'auto';
let mockPump = false;
let mockAmbientMode = 0;
let mockBrightness = 20;
const mockAmbientNames = ['RAINBRTH', 'BREATH', 'WARM', 'DUAL'];
let mockAiState = 'idle';
let mockAiResult = null;
let mockAiTimer = null;

function sendJson(response, status, body) {
  response.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Cache-Control': 'no-store'
  });
  response.end(JSON.stringify(body));
}

const server = http.createServer((request, response) => {
  if (request.url === '/api/control' && request.method === 'POST') {
    let body = '';
    request.on('data', (chunk) => { body += chunk; });
    request.on('end', () => {
      const params = new URLSearchParams(body);
      const action = params.get('action');
      const token = String(Date.now() >>> 0);
      ackToken = token;
      ackOk = true;

      const ambientAction = action?.startsWith('ambient_') || action === 'light_brightness';
      if (ambientAction && mockMode !== 'ambient') {
        sendJson(response, 409, { ok: false, error: 'ambient mode required' });
        return;
      }
      if (action === 'pump_on' && mockMode !== 'manual') {
        sendJson(response, 409, { ok: false, error: 'manual mode required' });
        return;
      }

      if (action === 'mode_auto') {
        mockMode = 'auto';
        mockPump = false;
        ackCode = '@ACK,MODE,AUTO';
      } else if (action === 'mode_manual') {
        mockMode = 'manual';
        mockPump = false;
        ackCode = '@ACK,MODE,MANUAL';
      } else if (action === 'mode_ambient') {
        mockMode = 'ambient';
        mockPump = false;
        ackCode = '@ACK,MODE,AMBIENT';
      } else if (action === 'ambient_next') {
        mockAmbientMode = (mockAmbientMode + 1) % mockAmbientNames.length;
        ackCode = `@ACK,AMBIENT,NEXT,${mockAmbientMode},${mockAmbientNames[mockAmbientMode]}`;
      } else if (action === 'ambient_prev') {
        mockAmbientMode = (mockAmbientMode + mockAmbientNames.length - 1) % mockAmbientNames.length;
        ackCode = `@ACK,AMBIENT,PREV,${mockAmbientMode},${mockAmbientNames[mockAmbientMode]}`;
      } else if (action === 'ambient_set') {
        const effect = Number(params.get('effect'));
        if (!Number.isInteger(effect) || effect < 0 || effect >= mockAmbientNames.length) {
          ackOk = false;
          ackCode = '@ERR,AMBIENT,BAD_EFFECT';
        } else {
          mockAmbientMode = effect;
          ackCode = `@ACK,AMBIENT,SET,${mockAmbientMode},${mockAmbientNames[mockAmbientMode]}`;
        }
      } else if (action === 'light_brightness') {
        const value = Number(params.get('value'));
        if (!Number.isInteger(value) || value < 0 || value > 100) {
          ackOk = false;
          ackCode = '@ERR,LIGHT,BAD_BRIGHTNESS';
        } else {
          mockBrightness = value;
          ackCode = `@ACK,LIGHT,BRIGHTNESS,${mockBrightness}`;
        }
      } else if (action === 'pump_on' && mockMode === 'manual') {
        mockPump = true;
        ackCode = '@ACK,PUMP,ON';
        setTimeout(() => { mockPump = false; }, 3000);
      } else if (action === 'pump_off' && mockMode === 'manual') {
        mockPump = false;
        ackCode = '@ACK,PUMP,OFF';
      } else if (action === 'ping') {
        ackCode = '@ACK,PING';
      } else {
        ackOk = false;
        ackCode = '@ERR,COMMAND,REJECTED';
      }

      sendJson(response, 200, { ok: true, token });
    });
    return;
  }

  if (request.url === '/api/diagnose' && request.method === 'POST') {
    if (mockAiState === 'running') {
      sendJson(response, 409, { ok: false, error: 'AI diagnosis already running' });
      return;
    }

    mockAiState = 'running';
    mockAiResult = null;
    clearTimeout(mockAiTimer);
    mockAiTimer = setTimeout(() => {
      mockAiState = 'success';
      mockAiResult = {
        ok: true,
        source: 'cloud_ai',
        degraded: false,
        model: 'qwen-plus',
        diagnosis: {
          level: 'warning',
          title: '土壤湿度略低，建议少量补水',
          summary: '当前温湿度与光照处于可接受范围，主要风险来自土壤湿度偏低。建议采用短时、分次补水，并观察湿度回升趋势。',
          actions: [
            '手动浇水 3 秒后等待 5 分钟，再查看土壤湿度变化。',
            '若湿度仍低于 45%，再次少量补水，避免一次浇水过多。',
            '保持当前光照和通风条件。'
          ],
          evidence: ['土壤湿度 35%', '空气温度 26.4°C', '空气湿度 61%', '环境光照 820 lx'],
          confidence: 91
        }
      };
    }, 900);
    sendJson(response, 202, { ok: true, state: 'running' });
    return;
  }

  if (request.url === '/api/ai-result' && request.method === 'GET') {
    sendJson(response, 200, {
      ok: true,
      state: mockAiState,
      gateway: mockAiState === 'success' ? mockAiResult : null,
      error: ''
    });
    return;
  }

  if (request.url === '/api/status') {
    sendJson(response, 200, {
      soil: 35,
      adc: 1409,
      rssi: -7,
      stm_online: true,
      dht_error: false,
      temp: 26.4,
      humidity: 61,
      lux: 820,
      mode: mockMode,
      pump: mockPump,
      ambient_mode: mockAmbientMode,
      ambient_effect: mockAmbientNames[mockAmbientMode],
      led_brightness: mockBrightness,
      ai_status: 'cloud',
      gateway_online: true,
      gateway_cloud: true,
      gateway_ip: '192.168.76.100',
      ack_token: ackToken,
      ack_ok: ackOk,
      ack_code: ackCode
    });
    return;
  }

  const file = request.url === '/' ? 'index.html' : request.url.slice(1);
  const target = path.resolve(root, file);
  if (!target.startsWith(root) || !fs.existsSync(target)) {
    response.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8' });
    response.end('Not found');
    return;
  }

  response.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
  fs.createReadStream(target).pipe(response);
});

server.listen(port, '127.0.0.1', () => {
  console.log(`Preview: http://127.0.0.1:${port}`);
});
