#include <Arduino.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include "esp32_page.h"

// 只需要修改这里的 Wi-Fi 名称和密码。
const char WIFI_SSID[] = "PlantAI";
const char WIFI_PASSWORD[] = "12345678";

// 备用直连热点：手机热点不稳定时，手机直接连接这个 Wi-Fi。
const char AP_SSID[] = "PlantDoctor-ESP32";
const char AP_PASSWORD[] = "12345678";

// ESP32-S3 与 STM32 调试串口连接：STM32 TX -> GPIO17，STM32 RX -> GPIO18。
constexpr int STM32_RX_PIN = 17;
constexpr int STM32_TX_PIN = 18;
constexpr uint32_t STM32_BAUD = 115200;

// 当前换算使 ADC 1409 约等于 34% - 35%。实测后可修改这两个校准值。
constexpr int SOIL_ADC_DRY = 0;
constexpr int SOIL_ADC_WET = 4095;

constexpr uint32_t STM32_OFFLINE_MS = 5000;
constexpr uint32_t WIFI_RETRY_MS = 30000;
constexpr uint16_t AI_DISCOVERY_PORT = 8789;
constexpr uint16_t AI_DISCOVERY_LOCAL_PORT = 8790;
constexpr uint32_t AI_DISCOVERY_INTERVAL_MS = 5000;
constexpr uint32_t AI_GATEWAY_STALE_MS = 15000;
constexpr uint32_t AI_HTTP_TIMEOUT_MS = 18000;
constexpr byte DNS_PORT = 53;
constexpr int AP_CHANNEL = 1;
constexpr int AP_MAX_CLIENTS = 4;

const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_GATEWAY(192, 168, 4, 1);
const IPAddress AP_SUBNET(255, 255, 255, 0);

WebServer server(80);
DNSServer dnsServer;
HardwareSerial stm32Serial(1);

String stm32Line;
int soilAdc = -1;
int soilPercent = -1;
float temperature = NAN;
float humidity = NAN;
float lightLux = NAN;
bool dhtError = true;
bool pumpRunning = false;
String controlMode = "auto";
uint8_t ambientModeIndex = 0;
String ambientEffect = "RAINBRTH";
uint8_t ledBrightness = 20;
uint32_t lastStm32DataMs = 0;
uint32_t lastWifiRetryMs = 0;
String lastAckToken;
String lastAckCode;
bool lastAckOk = false;

WiFiUDP aiDiscoveryUdp;
IPAddress aiGatewayIp;
uint16_t aiGatewayPort = 0;
bool aiGatewayCloud = false;
uint32_t lastGatewayDiscoverySentMs = 0;
uint32_t lastGatewaySeenMs = 0;

enum AiJobState : uint8_t {
  AI_JOB_IDLE = 0,
  AI_JOB_RUNNING,
  AI_JOB_SUCCESS,
  AI_JOB_ERROR
};

struct AiSnapshot {
  int soil;
  float temp;
  float humidity;
  float lux;
};

SemaphoreHandle_t aiMutex = nullptr;
AiJobState aiJobState = AI_JOB_IDLE;
String aiJobResult;
String aiJobError;
AiSnapshot aiSnapshot = {-1, NAN, NAN, NAN};

const char *wifiStatusName(wl_status_t status) {
  switch (status) {
    case WL_IDLE_STATUS: return "idle";
    case WL_NO_SSID_AVAIL: return "hotspot not found";
    case WL_SCAN_COMPLETED: return "scan completed";
    case WL_CONNECTED: return "connected";
    case WL_CONNECT_FAILED: return "password/authentication failed";
    case WL_CONNECTION_LOST: return "connection lost";
    case WL_DISCONNECTED: return "disconnected";
    default: return "unknown";
  }
}

bool aiGatewayOnline() {
  return WiFi.status() == WL_CONNECTED && aiGatewayPort != 0 &&
         lastGatewaySeenMs != 0 &&
         millis() - lastGatewaySeenMs < AI_GATEWAY_STALE_MS;
}

IPAddress wifiBroadcastAddress() {
  const IPAddress ip = WiFi.localIP();
  const IPAddress mask = WiFi.subnetMask();
  return IPAddress(ip[0] | static_cast<uint8_t>(~mask[0]),
                   ip[1] | static_cast<uint8_t>(~mask[1]),
                   ip[2] | static_cast<uint8_t>(~mask[2]),
                   ip[3] | static_cast<uint8_t>(~mask[3]));
}

void sendGatewayDiscovery() {
  if (WiFi.status() != WL_CONNECTED) return;

  static const char query[] = "PLANT_AI_DISCOVER_V1";
  const IPAddress broadcast = wifiBroadcastAddress();
  if (aiDiscoveryUdp.beginPacket(broadcast, AI_DISCOVERY_PORT)) {
    aiDiscoveryUdp.write(reinterpret_cast<const uint8_t *>(query), strlen(query));
    aiDiscoveryUdp.endPacket();
    lastGatewayDiscoverySentMs = millis();
  }
}

void processGatewayDiscovery() {
  int packetSize = aiDiscoveryUdp.parsePacket();
  while (packetSize > 0) {
    char replyBuffer[80];
    const int length = aiDiscoveryUdp.read(replyBuffer, sizeof(replyBuffer) - 1);
    if (length > 0) {
      replyBuffer[length] = '\0';
      String reply(replyBuffer);
      reply.trim();

      if (reply.startsWith("PLANT_AI_GATEWAY_V1|")) {
        const int firstSeparator = reply.indexOf('|');
        const int secondSeparator = reply.indexOf('|', firstSeparator + 1);
        const int port = secondSeparator > firstSeparator
                             ? reply.substring(firstSeparator + 1, secondSeparator).toInt()
                             : 0;
        if (port > 0 && port <= 65535) {
          const bool changed = aiGatewayPort != static_cast<uint16_t>(port) ||
                               aiGatewayIp != aiDiscoveryUdp.remoteIP();
          aiGatewayIp = aiDiscoveryUdp.remoteIP();
          aiGatewayPort = static_cast<uint16_t>(port);
          aiGatewayCloud = reply.substring(secondSeparator + 1) == "cloud_ready";
          lastGatewaySeenMs = millis();

          if (changed) {
            Serial.print("AI gateway discovered: http://");
            Serial.print(aiGatewayIp);
            Serial.print(':');
            Serial.println(aiGatewayPort);
          }
        }
      }
    }
    packetSize = aiDiscoveryUdp.parsePacket();
  }
}

void maintainGatewayDiscovery() {
  if (WiFi.status() != WL_CONNECTED) {
    aiGatewayPort = 0;
    aiGatewayCloud = false;
    lastGatewaySeenMs = 0;
    return;
  }

  if (lastGatewaySeenMs != 0 &&
      millis() - lastGatewaySeenMs >= AI_GATEWAY_STALE_MS) {
    aiGatewayPort = 0;
    aiGatewayCloud = false;
    lastGatewaySeenMs = 0;
  }

  if (lastGatewayDiscoverySentMs == 0 ||
      millis() - lastGatewayDiscoverySentMs >= AI_DISCOVERY_INTERVAL_MS) {
    sendGatewayDiscovery();
  }
}

bool scanTargetHotspot() {
  Serial.print("Scanning for hotspot: ");
  Serial.println(WIFI_SSID);

  const int count = WiFi.scanNetworks(false, true);
  bool found = false;
  for (int i = 0; i < count; ++i) {
    if (WiFi.SSID(i) == WIFI_SSID) {
      found = true;
      Serial.print("Hotspot found, channel=");
      Serial.print(WiFi.channel(i));
      Serial.print(", RSSI=");
      Serial.print(WiFi.RSSI(i));
      Serial.println(" dBm");
      break;
    }
  }
  WiFi.scanDelete();

  if (!found) {
    Serial.println("Hotspot not found. ESP32-S3 supports 2.4 GHz Wi-Fi only.");
  }
  return found;
}

bool containsAny(const String &text, const char *a, const char *b) {
  return text.indexOf(a) >= 0 || text.indexOf(b) >= 0;
}

bool extractNumberAfter(const String &text, const String &lower,
                        const char *keyword, float &value) {
  int position = lower.indexOf(keyword);
  if (position < 0) return false;

  position += strlen(keyword);
  while (position < static_cast<int>(text.length())) {
    const char c = text[position];
    if ((c >= '0' && c <= '9') || c == '-' || c == '.') break;
    position++;
  }

  if (position >= static_cast<int>(text.length())) return false;
  value = text.substring(position).toFloat();
  return true;
}

int adcToSoilPercent(int adc) {
  if (SOIL_ADC_WET == SOIL_ADC_DRY) return -1;
  const long percent = map(adc, SOIL_ADC_DRY, SOIL_ADC_WET, 0, 100);
  return constrain(static_cast<int>(percent), 0, 100);
}

const char *ambientEffectName(uint8_t index) {
  switch (index) {
    case 0: return "RAINBRTH";
    case 1: return "BREATH";
    case 2: return "WARM";
    case 3: return "DUAL";
    default: return "RAINBRTH";
  }
}

void parseAmbientCode(const String &code) {
  const int prefix = code.indexOf("@ACK,AMBIENT,");
  if (prefix < 0) return;

  const int actionEnd = code.indexOf(',', prefix + 13);
  const int indexEnd = actionEnd >= 0 ? code.indexOf(',', actionEnd + 1) : -1;
  if (actionEnd < 0 || indexEnd < 0) return;

  const int index = code.substring(actionEnd + 1, indexEnd).toInt();
  ambientModeIndex = constrain(index, 0, 3);
  ambientEffect = code.substring(indexEnd + 1);
  ambientEffect.trim();
  ambientEffect.toUpperCase();
}

void parseLightCode(const String &code) {
  const int prefix = code.indexOf("@ACK,LIGHT,BRIGHTNESS,");
  if (prefix < 0) return;
  const int value = code.substring(prefix + 22).toInt();
  ledBrightness = constrain(value, 0, 100);
}

void parseTelemetryField(const String &line, const char *field, String &target) {
  const int start = line.indexOf(field);
  if (start < 0) return;
  const int valueStart = start + strlen(field);
  const int end = line.indexOf(',', valueStart);
  target = line.substring(valueStart, end >= 0 ? end : line.length());
  target.trim();
  target.toUpperCase();
}

void parseStm32Line(const String &line) {
  String lower = line;
  lower.toLowerCase();
  float value = 0;

  if (lower.startsWith("@ack,") || lower.startsWith("@err,")) {
    const int tokenPosition = line.lastIndexOf(',');
    lastAckOk = lower.startsWith("@ack,");
    lastAckCode = tokenPosition > 0 ? line.substring(0, tokenPosition) : line;
    lastAckToken = tokenPosition > 0 ? line.substring(tokenPosition + 1) : "";
    lastAckToken.trim();
    Serial.print("STM32 command response: ");
    Serial.print(lastAckCode);
    Serial.print(", token=");
    Serial.println(lastAckToken);

    if (lastAckOk && lower.indexOf("@ack,mode,auto,") >= 0) {
      controlMode = "auto";
      pumpRunning = false;
    } else if (lastAckOk && lower.indexOf("@ack,mode,manual,") >= 0) {
      controlMode = "manual";
      pumpRunning = false;
    } else if (lastAckOk && lower.indexOf("@ack,mode,ambient,") >= 0) {
      controlMode = "ambient";
      pumpRunning = false;
    } else if (lastAckOk && lower.indexOf("@ack,ambient,") >= 0) {
      controlMode = "ambient";
      parseAmbientCode(line.substring(0, tokenPosition > 0 ? tokenPosition : line.length()));
    } else if (lastAckOk && lower.indexOf("@ack,light,brightness,") >= 0) {
      parseLightCode(line.substring(0, tokenPosition > 0 ? tokenPosition : line.length()));
    }
  }

  if (lower.indexOf("mode=ambient") >= 0) controlMode = "ambient";
  else if (lower.indexOf("mode=manual") >= 0) controlMode = "manual";
  else if (lower.indexOf("mode=auto") >= 0) controlMode = "auto";

  parseTelemetryField(line, "EFFECT=", ambientEffect);
  if (ambientEffect == "RAINBRTH") ambientModeIndex = 0;
  else if (ambientEffect == "BREATH") ambientModeIndex = 1;
  else if (ambientEffect == "WARM") ambientModeIndex = 2;
  else if (ambientEffect == "DUAL") ambientModeIndex = 3;
  float ledValue = 0;
  if (extractNumberAfter(line, lower, "led", ledValue)) {
    ledBrightness = constrain(static_cast<int>(ledValue), 0, 100);
  }

  // 兼容示例：soil adc: 1409、soil_adc=1409、ADC:1409。
  if (lower.indexOf("soil") >= 0) {
    if (extractNumberAfter(line, lower, "adc", value) ||
        extractNumberAfter(line, lower, "soil", value)) {
      soilAdc = constrain(static_cast<int>(value), 0, 4095);
      soilPercent = adcToSoilPercent(soilAdc);
    }
  }

  if (extractNumberAfter(line, lower, "temp", value) ||
      extractNumberAfter(line, lower, "temperature", value)) {
    temperature = value;
    dhtError = false;
  }

  if (extractNumberAfter(line, lower, "humi", value) ||
      extractNumberAfter(line, lower, "humidity", value)) {
    humidity = value;
    dhtError = false;
  }

  if (extractNumberAfter(line, lower, "lux", value) ||
      extractNumberAfter(line, lower, "light", value)) {
    lightLux = value;
  }

  if (lower.indexOf("dht") >= 0 &&
      (containsAny(lower, "error", "fail") || lower.indexOf("timeout") >= 0)) {
    dhtError = true;
    temperature = NAN;
    humidity = NAN;
  }

  if (lower.indexOf("pump") >= 0) {
    if (containsAny(lower, "on", "run")) pumpRunning = true;
    if (containsAny(lower, "off", "stop")) pumpRunning = false;
  }
}

void readStm32Serial() {
  while (stm32Serial.available() > 0) {
    const char c = static_cast<char>(stm32Serial.read());
    lastStm32DataMs = millis();

    if (c == '\n') {
      stm32Line.trim();
      if (!stm32Line.isEmpty()) {
        Serial.print("STM32: ");
        Serial.println(stm32Line);
        parseStm32Line(stm32Line);
      }
      stm32Line = "";
    } else if (c != '\r') {
      if (stm32Line.length() < 180) {
        stm32Line += c;
      } else {
        stm32Line = "";
      }
    }
  }
}

void appendNullableNumber(String &json, float value, int digits) {
  if (isnan(value)) {
    json += "null";
  } else {
    json += String(value, digits);
  }
}

String jsonEscape(const String &value) {
  String escaped;
  escaped.reserve(value.length() + 8);
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (c == '"' || c == '\\') {
      escaped += '\\';
      escaped += c;
    } else if (c == '\n') {
      escaped += F("\\n");
    } else if (c != '\r' && static_cast<uint8_t>(c) >= 0x20) {
      escaped += c;
    }
  }
  return escaped;
}

void finishAiJob(AiJobState state, const String &result, const String &error) {
  if (aiMutex == nullptr) return;
  if (xSemaphoreTake(aiMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
    aiJobState = state;
    aiJobResult = result;
    aiJobError = error;
    xSemaphoreGive(aiMutex);
  }
}

void aiDiagnosisTask(void *parameter) {
  (void)parameter;
  AiSnapshot snapshot;
  IPAddress gatewayIp;
  uint16_t gatewayPort = 0;

  if (xSemaphoreTake(aiMutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
    vTaskDelete(nullptr);
    return;
  }
  snapshot = aiSnapshot;
  gatewayIp = aiGatewayIp;
  gatewayPort = aiGatewayPort;
  xSemaphoreGive(aiMutex);

  String payload;
  payload.reserve(128);
  payload += F("{\"plant\":\"未指定植物\",\"soil\":");
  if (snapshot.soil >= 0) payload += String(snapshot.soil);
  else payload += F("null");
  payload += F(",\"temp\":");
  appendNullableNumber(payload, snapshot.temp, 1);
  payload += F(",\"humidity\":");
  appendNullableNumber(payload, snapshot.humidity, 0);
  payload += F(",\"lux\":");
  appendNullableNumber(payload, snapshot.lux, 0);
  payload += '}';

  String url = F("http://");
  url += gatewayIp.toString();
  url += ':';
  url += String(gatewayPort);
  url += F("/api/diagnose");

  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(AI_HTTP_TIMEOUT_MS);
  if (!http.begin(url)) {
    finishAiJob(AI_JOB_ERROR, "", "gateway connection initialization failed");
    vTaskDelete(nullptr);
    return;
  }

  http.addHeader("Content-Type", "application/json; charset=utf-8");
  const int statusCode = http.POST(payload);
  const String response = statusCode > 0 ? http.getString() : String();
  http.end();

  if (statusCode == 200 && response.startsWith("{")) {
    finishAiJob(AI_JOB_SUCCESS, response, "");
  } else {
    String error = F("gateway HTTP ");
    error += String(statusCode);
    finishAiJob(AI_JOB_ERROR, "", error);
  }

  vTaskDelete(nullptr);
}

void handleAiStart() {
  if (!aiGatewayOnline()) {
    server.send(503, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"AI gateway offline\"}");
    return;
  }

  if (aiMutex == nullptr ||
      xSemaphoreTake(aiMutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
    server.send(503, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"AI task unavailable\"}");
    return;
  }

  if (aiJobState == AI_JOB_RUNNING) {
    xSemaphoreGive(aiMutex);
    server.send(409, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"AI diagnosis already running\"}");
    return;
  }

  aiSnapshot.soil = soilPercent;
  aiSnapshot.temp = temperature;
  aiSnapshot.humidity = humidity;
  aiSnapshot.lux = lightLux;
  aiJobState = AI_JOB_RUNNING;
  aiJobResult = "";
  aiJobError = "";
  xSemaphoreGive(aiMutex);

  BaseType_t created = xTaskCreate(aiDiagnosisTask, "ai_diag", 8192, nullptr, 2, nullptr);
  if (created != pdPASS) {
    finishAiJob(AI_JOB_ERROR, "", "failed to create AI task");
    server.send(503, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"failed to create AI task\"}");
    return;
  }

  server.send(202, "application/json; charset=utf-8",
              "{\"ok\":true,\"state\":\"running\"}");
}

void handleAiResult() {
  AiJobState state;
  String result;
  String error;

  if (aiMutex == nullptr ||
      xSemaphoreTake(aiMutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
    server.send(503, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"AI task unavailable\"}");
    return;
  }
  state = aiJobState;
  result = aiJobResult;
  error = aiJobError;
  xSemaphoreGive(aiMutex);

  const char *stateName = "idle";
  if (state == AI_JOB_RUNNING) stateName = "running";
  else if (state == AI_JOB_SUCCESS) stateName = "success";
  else if (state == AI_JOB_ERROR) stateName = "error";

  String json;
  json.reserve(result.length() + error.length() + 96);
  json += F("{\"ok\":true,\"state\":\"");
  json += stateName;
  json += F("\",\"gateway\":");
  if (state == AI_JOB_SUCCESS && result.startsWith("{")) json += result;
  else json += F("null");
  json += F(",\"error\":\"");
  json += jsonEscape(error);
  json += F("\"}");

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json; charset=utf-8", json);
}

void handleStatus() {
  const bool stm32Online = lastStm32DataMs != 0 &&
                           millis() - lastStm32DataMs < STM32_OFFLINE_MS;

  String json;
  json.reserve(340);
  json += F("{\"soil\":");
  if (soilPercent >= 0) json += String(soilPercent);
  else json += F("null");
  json += F(",\"adc\":");
  if (soilAdc >= 0) json += String(soilAdc);
  else json += F("null");
  json += F(",\"rssi\":");
  if (WiFi.status() == WL_CONNECTED) json += String(WiFi.RSSI());
  else json += F("null");
  json += F(",\"stm_online\":");
  json += stm32Online ? F("true") : F("false");
  json += F(",\"dht_error\":");
  json += dhtError ? F("true") : F("false");
  json += F(",\"temp\":");
  appendNullableNumber(json, temperature, 1);
  json += F(",\"humidity\":");
  appendNullableNumber(json, humidity, 0);
  json += F(",\"lux\":");
  appendNullableNumber(json, lightLux, 0);
  json += F(",\"mode\":\"");
  json += controlMode;
  json += F("\"");
  json += F(",\"pump\":");
  json += pumpRunning ? F("true") : F("false");
  json += F(",\"ambient_mode\":");
  json += String(ambientModeIndex);
  json += F(",\"ambient_effect\":\"");
  json += jsonEscape(ambientEffect);
  json += F("\",\"led_brightness\":");
  json += String(ledBrightness);
  const bool gatewayOnline = aiGatewayOnline();
  json += F(",\"ai_status\":\"");
  json += gatewayOnline ? (aiGatewayCloud ? F("cloud") : F("gateway")) : F("local");
  json += F("\",\"gateway_online\":");
  json += gatewayOnline ? F("true") : F("false");
  json += F(",\"gateway_cloud\":");
  json += (gatewayOnline && aiGatewayCloud) ? F("true") : F("false");
  json += F(",\"gateway_ip\":\"");
  if (gatewayOnline) json += aiGatewayIp.toString();
  json += F("\"}");
  json.remove(json.length() - 1);
  json += F(",\"ack_token\":\"");
  json += lastAckToken;
  json += F("\",\"ack_ok\":");
  json += lastAckOk ? F("true") : F("false");
  json += F(",\"ack_code\":\"");
  json += lastAckCode;
  json += F("\"}");

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json; charset=utf-8", json);
}

void handleControl() {
  if (!server.hasArg("action")) {
    server.send(400, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"missing action\"}");
    return;
  }

  const bool stm32Online = lastStm32DataMs != 0 &&
                           millis() - lastStm32DataMs < STM32_OFFLINE_MS;
  if (!stm32Online) {
    server.send(503, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"stm32 offline\"}");
    return;
  }

  const String token = String(millis());
  const String action = server.arg("action");
  String command;

  const bool ambientAction = action.startsWith("ambient_") ||
                             action == "light_brightness";
  if (ambientAction && controlMode != "ambient") {
    server.send(409, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"ambient mode required\"}");
    return;
  }
  if (action == "pump_on" && controlMode != "manual") {
    server.send(409, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"manual mode required\"}");
    return;
  }

  if (action == "ping") {
    command = F("esp_ping ");
    command += token;
  } else if (action == "mode_auto") {
    command = F("esp_mode auto ");
    command += token;
  } else if (action == "mode_manual") {
    command = F("esp_mode manual ");
    command += token;
  } else if (action == "mode_ambient") {
    command = F("esp_mode ambient ");
    command += token;
  } else if (action == "ambient_next") {
    command = F("esp_ambient next ");
    command += token;
  } else if (action == "ambient_prev") {
    command = F("esp_ambient prev ");
    command += token;
  } else if (action == "ambient_set") {
    const int effect = server.hasArg("effect") ? server.arg("effect").toInt() : -1;
    if (effect < 0 || effect > 3) {
      server.send(400, "application/json; charset=utf-8",
                  "{\"ok\":false,\"error\":\"invalid ambient effect\"}");
      return;
    }
    command = F("esp_ambient set ");
    command += String(effect);
    command += ' ';
    command += token;
  } else if (action == "light_brightness") {
    const int percent = server.hasArg("value") ? server.arg("value").toInt() : -1;
    if (percent < 0 || percent > 100) {
      server.send(400, "application/json; charset=utf-8",
                  "{\"ok\":false,\"error\":\"invalid brightness\"}");
      return;
    }
    command = F("esp_light brightness ");
    command += String(percent);
    command += ' ';
    command += token;
  } else if (action == "pump_on") {
    int durationMs = server.hasArg("duration") ? server.arg("duration").toInt() : 3000;
    durationMs = constrain(durationMs, 500, 5000);
    command = F("esp_pump on ");
    command += String(durationMs);
    command += ' ';
    command += token;
  } else if (action == "pump_off") {
    command = F("esp_pump off ");
    command += token;
  } else {
    server.send(400, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"unsupported action\"}");
    return;
  }

  lastAckToken = "";
  lastAckCode = "";
  lastAckOk = false;
  stm32Serial.print(command);
  stm32Serial.print("\r\n");

  String response = F("{\"ok\":true,\"token\":\"");
  response += token;
  response += F("\"}");
  server.send(200, "application/json; charset=utf-8", response);
}

void redirectToConsole() {
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.sendHeader("Cache-Control", "no-store");
  server.send(302, "text/plain; charset=utf-8", "Opening AI Plant Doctor...");
}

void startWebServer() {
  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html; charset=utf-8", PAGE);
  });

  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/control", HTTP_POST, handleControl);
  server.on("/api/diagnose", HTTP_POST, handleAiStart);
  server.on("/api/ai-result", HTTP_GET, handleAiResult);

  // Captive-portal probes used by Android, iOS/macOS and Windows.
  server.on("/generate_204", HTTP_ANY, redirectToConsole);
  server.on("/gen_204", HTTP_ANY, redirectToConsole);
  server.on("/hotspot-detect.html", HTTP_ANY, redirectToConsole);
  server.on("/library/test/success.html", HTTP_ANY, redirectToConsole);
  server.on("/connecttest.txt", HTTP_ANY, redirectToConsole);
  server.on("/ncsi.txt", HTTP_ANY, redirectToConsole);
  server.on("/redirect", HTTP_ANY, redirectToConsole);
  server.on("/canonical.html", HTTP_ANY, redirectToConsole);
  server.on("/success.txt", HTTP_ANY, redirectToConsole);
  server.on("/favicon.ico", HTTP_GET, []() {
    server.send(204);
  });

  server.onNotFound([]() {
    redirectToConsole();
  });

  server.begin();
  Serial.println("HTTP server started");
}

void startDirectAccessPoint() {
  if (!WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET)) {
    Serial.println("Failed to configure the direct Wi-Fi IP address.");
  }

  const bool started = WiFi.softAP(AP_SSID, AP_PASSWORD, AP_CHANNEL, false,
                                   AP_MAX_CLIENTS);
  if (started) {
    dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
    dnsServer.start(DNS_PORT, "*", AP_IP);
    Serial.println("Direct connection is ready:");
    Serial.print("  Wi-Fi: ");
    Serial.println(AP_SSID);
    Serial.print("  Page: http://");
    Serial.println(WiFi.softAPIP());
    Serial.println("  Captive portal DNS started");
  } else {
    Serial.println("Failed to start the direct Wi-Fi access point.");
  }
}

void connectWifi() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  startDirectAccessPoint();
  // Clear only the current link state. Connect directly so a transient scan miss
  // cannot prevent the station interface from ever trying the configured SSID.
  WiFi.disconnect(false, false);
  delay(300);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to Wi-Fi");
  const uint32_t startedAt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startedAt < 20000) {
    delay(300);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Phone-hotspot page: http://");
    Serial.println(WiFi.localIP());
  } else {
    Serial.print("Wi-Fi connection timeout, status=");
    Serial.print(static_cast<int>(WiFi.status()));
    Serial.print(" (");
    Serial.print(wifiStatusName(WiFi.status()));
    Serial.println("). Retrying in loop().");
  }
}

void maintainWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - lastWifiRetryMs < WIFI_RETRY_MS) return;

  lastWifiRetryMs = millis();
  Serial.print("Wi-Fi disconnected, status=");
  Serial.print(static_cast<int>(WiFi.status()));
  Serial.print(" (");
  Serial.print(wifiStatusName(WiFi.status()));
  Serial.println("), reconnecting...");
  WiFi.disconnect(false, false);
  delay(100);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nAI Plant Doctor starting...");

  stm32Line.reserve(192);
  lastAckToken.reserve(16);
  lastAckCode.reserve(40);
  aiJobResult.reserve(2800);
  aiJobError.reserve(96);
  aiMutex = xSemaphoreCreateMutex();
  stm32Serial.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
  connectWifi();
  aiDiscoveryUdp.begin(AI_DISCOVERY_LOCAL_PORT);
  Serial.print("AI gateway discovery UDP listening on port ");
  Serial.println(AI_DISCOVERY_LOCAL_PORT);
  startWebServer();
}

void loop() {
  readStm32Serial();
  maintainWifi();
  processGatewayDiscovery();
  maintainGatewayDiscovery();
  dnsServer.processNextRequest();
  server.handleClient();
  delay(2);
}
