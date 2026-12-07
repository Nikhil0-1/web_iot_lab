#include "web_api.h"
#include <ArduinoJson.h>

WebApiServer webApiServer;

extern uint8_t g_dev1ActiveProject;
extern String g_dev1ActiveClientId;
extern unsigned long g_dev1LastHeartbeatMs;
extern String g_dev1NoticeMsg;
extern int g_dev1NoticeSpeed;
extern int g_dev1NoticeFont;
extern String g_dev1NoticeAlign;
extern bool g_dev1NoticeDirty;
extern int g_dev1SmokeThreshold;
extern bool g_dev1BuzzerActive;
extern bool g_dev1BuzzerMuted;
extern void triggerDev1BuzzerChirp(uint16_t durationMs);

static uint8_t parseHub1ProjId(const String& idRaw) {
  String id = idRaw;
  id.trim();
  id.toLowerCase();
  if (id.length() == 0) return 0;
  int numeric = id.toInt();
  if (numeric >= 1 && numeric <= 12) return (uint8_t)numeric;
  if (id.startsWith("01") || id.indexOf("terrascan") >= 0) return 1;
  if (id.startsWith("02") || id.indexOf("rain") >= 0) return 2;
  if (id.startsWith("03") || id.indexOf("terraiq") >= 0) return 3;
  if (id.startsWith("04") || id.indexOf("atmos") >= 0) return 4;
  if (id.startsWith("05") || id.indexOf("air") >= 0) return 5;
  if (id.startsWith("06") || id.indexOf("gas") >= 0) return 6;
  if (id.startsWith("07") || id.indexOf("ldr") >= 0) return 7;
  if (id.startsWith("08") || id.indexOf("thermo") >= 0) return 8;
  if (id.startsWith("09") || id.indexOf("level") >= 0) return 9;
  if (id.startsWith("10") || id.indexOf("fire") >= 0 || id.indexOf("smoke") >= 0) return 10;
  if (id.startsWith("11") || id.indexOf("tds") >= 0) return 11;
  if (id.startsWith("12") || id.indexOf("notice") >= 0) return 12;
  return 0;
}

WebApiServer::WebApiServer() : _server(WEB_SERVER_PORT) {}

void WebApiServer::begin() {
  setupRoutes();
  _server.begin();
  Serial.println(F("[HTTP] REST API Server started on port 80."));
}

void WebApiServer::update() {
  _server.handleClient();
}

void WebApiServer::sendCorsHeaders() {
  _server.sendHeader(F("Access-Control-Allow-Origin"), F("*"));
  _server.sendHeader(F("Access-Control-Allow-Methods"), F("GET, POST, OPTIONS"));
  _server.sendHeader(F("Access-Control-Allow-Headers"), F("Content-Type, Accept, Authorization, X-Requested-With"));
  _server.sendHeader(F("Access-Control-Allow-Private-Network"), F("true"));
}

void WebApiServer::handleOptions() {
  sendCorsHeaders();
  _server.send(204);
}

void WebApiServer::setupRoutes() {
  _server.on(F("/"), HTTP_GET, [this]() { handleRoot(); });
  _server.on(F("/api/health"), HTTP_GET, [this]() { handleHealth(); });
  _server.on(F("/api/device"), HTTP_GET, [this]() { handleDevice(); });
  _server.on(F("/api/telemetry"), HTTP_GET, [this]() { handleTelemetry(); });
  _server.on(F("/api/sensors"), HTTP_GET, [this]() { handleSensors(); });
  _server.on(F("/api/readings"), HTTP_GET, [this]() { handleReadings(); });
  _server.on(F("/api/project/select"), HTTP_POST, [this]() { handleProjectSelect(); });
  _server.on(F("/api/project/disconnect"), HTTP_POST, [this]() { handleProjectDisconnect(); });

  _server.on(F("/api/config"), HTTP_GET, [this]() { handleGetConfig(); });
  _server.on(F("/api/config"), HTTP_POST, [this]() { handlePostConfig(); });
  _server.on(F("/api/command"), HTTP_POST, [this]() { handleCommand(); });

  // Handle CORS Preflight for all endpoints
  _server.on(F("/api/project/select"), HTTP_OPTIONS, [this]() { handleOptions(); });
  _server.on(F("/api/project/disconnect"), HTTP_OPTIONS, [this]() { handleOptions(); });
  _server.on(F("/api/config"), HTTP_OPTIONS, [this]() { handleOptions(); });
  _server.on(F("/api/command"), HTTP_OPTIONS, [this]() { handleOptions(); });

  _server.onNotFound([this]() {
    if (_server.method() == HTTP_OPTIONS) handleOptions();
    else handleNotFound();
  });
}

void WebApiServer::handleRoot() {
  sendCorsHeaders();
  String html = F("<!DOCTYPE html><html><head><meta charset='utf-8'><title>Device 1 — Sensors Hub</title>"
                  "<style>body{font-family:sans-serif;padding:24px;background:#f8fafc;color:#0f172a;max-width:700px;margin:auto;}"
                  "h1{color:#0284c7;}a{color:#0284c7;text-decoration:none;}a:hover{text-decoration:underline;}"
                  ".card{background:#fff;padding:16px 20px;border-radius:10px;border:1px solid #e2e8f0;margin-bottom:16px;}"
                  "code{background:#e2e8f0;padding:2px 6px;border-radius:4px;font-size:0.9em;}"
                  "</style></head><body>"
                  "<h1>Tech IoT Warriors &middot; Sensors Hub (Device 1)</h1>"
                  "<div class='card'>"
                  "<p><strong>Device ID:</strong> esp8266-sensors-hub-01</p>"
                  "<p><strong>Firmware:</strong> v2.4.0 (Universal Monitoring Engine)</p>"
                  "<p><strong>Network:</strong> ");
  html += wifiManager.getModeString();
  html += F(" &bull; IP: ");
  html += wifiManager.getIpAddress();
  html += F("</p>"
            "<p><strong>Supported Projects:</strong> 01 to 12 (Category A)</p>"
            "</div>"
            "<div class='card'><h3>Active API Endpoints</h3><ul>"
            "<li><a href='/api/health'><code>/api/health</code></a> &mdash; Liveness check</li>"
            "<li><a href='/api/device'><code>/api/device</code></a> &mdash; Hardware metadata</li>"
            "<li><a href='/api/telemetry'><code>/api/telemetry</code></a> &mdash; Full 12-project snapshot</li>"
            "<li><a href='/api/sensors'><code>/api/sensors</code></a> &mdash; Sensor diagnostic array</li>"
            "<li><a href='/api/readings?project=01'><code>/api/readings?project=01</code></a> &mdash; Individual project reading</li>"
            "<li><a href='/api/config'><code>/api/config</code></a> &mdash; Calibration parameters</li>"
            "</ul></div>"
            "<p style='color:#64748b;font-size:0.85em;'>Connect via the web dashboard at <code>IoT-Projects-Lab/index.html</code></p>"
            "</body></html>");
  _server.send(200, F("text/html"), html);
}

void WebApiServer::handleHealth() {
  sendCorsHeaders();
  StaticJsonDocument<256> doc;
  doc["status"] = "ok";
  doc["deviceId"] = DEVICE_ID;
  doc["uptime"] = telemetryManager.data.uptimeSeconds;
  doc["freeHeap"] = ESP.getFreeHeap();
  doc["wifiConnected"] = wifiManager.isConnected();

  String res;
  serializeJson(doc, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleDevice() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  doc["deviceId"] = DEVICE_ID;
  doc["deviceType"] = DEVICE_TYPE;
  doc["firmwareVersion"] = FIRMWARE_VERSION;
  doc["ip"] = wifiManager.getIpAddress();
  doc["mac"] = wifiManager.getMacAddress();
  doc["mode"] = "hardware";
  doc["category"] = "A";
  doc["totalProjects"] = 12;
  doc["activeProject"] = g_dev1ActiveProject;

  JsonArray projs = doc.createNestedArray("supportedProjects");
  const char* ids[] = {
    "01-terrascan-x-elite", "02-rainwatch-ai", "03-terraiq", "04-atmos-ai",
    "05-smart-air-quality-monitor", "06-gas-leakage-detector", "07-ldr-light-intensity-monitor",
    "08-digital-thermometer", "09-water-level-monitor", "10-fire-smoke-alert",
    "11-tds-water-quality-monitor", "12-digital-notice-board"
  };
  for (size_t i = 0; i < 12; i++) {
    projs.add(ids[i]);
  }

  String res;
  serializeJson(doc, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleTelemetry() {
  sendCorsHeaders();
  DynamicJsonDocument doc(2048);
  JsonObject root = doc.to<JsonObject>();
  telemetryManager.serializeAll(root);

  String res;
  serializeJson(doc, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleSensors() {
  sendCorsHeaders();
  DynamicJsonDocument doc(1536);
  JsonArray arr = doc.createNestedArray("sensors");
  telemetryManager.serializeSensorsHealth(arr);

  doc["timestamp"] = telemetryManager.data.timestampMs;
  doc["deviceId"] = DEVICE_ID;

  String res;
  serializeJson(doc, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleProjectSelect() {
  sendCorsHeaders();
  if (!_server.hasArg(F("plain"))) {
    _server.send(400, F("application/json"), F("{\"error\":\"Missing JSON body\"}"));
    return;
  }
  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, _server.arg(F("plain")))) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid JSON\"}"));
    return;
  }
  uint8_t n = doc["projectNumber"] | 0;
  if (n == 0 && !doc["projectId"].isNull()) n = parseHub1ProjId(doc["projectId"].as<String>());
  if (n < 1 || n > 12) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid project for Device 1 (01..12)\"}"));
    return;
  }
  g_dev1ActiveProject = n;
  g_dev1ActiveClientId = doc["clientId"] | "";
  g_dev1LastHeartbeatMs = millis();
  triggerDev1BuzzerChirp(85);

  StaticJsonDocument<192> resp;
  resp["success"] = true;
  resp["activeProject"] = g_dev1ActiveProject;
  resp["buzzerMuted"] = g_dev1BuzzerMuted;
  String res; serializeJson(resp, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleProjectDisconnect() {
  sendCorsHeaders();
  String reqClient = "";
  if (_server.hasArg(F("plain"))) {
    StaticJsonDocument<192> doc;
    if (!deserializeJson(doc, _server.arg(F("plain")))) reqClient = doc["clientId"] | "";
  }
  if (g_dev1ActiveClientId.length() == 0 || reqClient.length() == 0 || reqClient == g_dev1ActiveClientId) {
    g_dev1ActiveProject = 0;
    g_dev1ActiveClientId = "";
    g_dev1BuzzerActive = false;
    digitalWrite(PIN_BUZZER, LOW);
  }
  _server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":0}"));
}

void WebApiServer::handleReadings() {
  sendCorsHeaders();

  int projectNum = g_dev1ActiveProject > 0 ? g_dev1ActiveProject : 1;
  if (_server.hasArg(F("project"))) {
    uint8_t parsed = parseHub1ProjId(_server.arg(F("project")));
    if (parsed > 0) projectNum = parsed;
  } else if (_server.hasArg(F("p"))) {
    uint8_t parsed = parseHub1ProjId(_server.arg(F("p")));
    if (parsed > 0) projectNum = parsed;
  } else if (_server.hasArg(F("id"))) {
    uint8_t parsed = parseHub1ProjId(_server.arg(F("id")));
    if (parsed > 0) projectNum = parsed;
  }

  if (projectNum < 1 || projectNum > 12) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid project. Device 1 supports projects 01 through 12.\"}"));
    return;
  }

  String reqClient = _server.hasArg(F("clientId")) ? _server.arg(F("clientId")) : "";
  if (g_dev1ActiveProject != 0 && g_dev1ActiveProject != projectNum) {
    StaticJsonDocument<256> conflict;
    conflict["sessionConflict"] = true;
    conflict["activeProject"] = g_dev1ActiveProject;
    conflict["error"] = String("OLED is currently displaying Project ") + String(g_dev1ActiveProject) + ". Click Connect to switch OLED.";
    String out; serializeJson(conflict, out);
    _server.send(200, F("application/json"), out);
    return;
  }

  if (g_dev1ActiveProject == 0) {
    g_dev1ActiveProject = (uint8_t)projectNum;
    g_dev1ActiveClientId = reqClient;
  }
  g_dev1LastHeartbeatMs = millis();

  StaticJsonDocument<512> doc;
  JsonObject root = doc.to<JsonObject>();
  telemetryManager.serializeProject(projectNum, root);
  if (projectNum == 12) {
    root["active_message"] = g_dev1NoticeMsg;
    root["scroll_speed"] = g_dev1NoticeSpeed;
    root["font_size"] = g_dev1NoticeFont;
    root["align"] = g_dev1NoticeAlign;
  }

  String res;
  serializeJson(doc, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleGetConfig() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  JsonObject root = doc.to<JsonObject>();
  doc["deviceId"] = DEVICE_ID;
  JsonObject calObj = root.createNestedObject("calibration");
  calibrationManager.toJson(calObj);

  String res;
  serializeJson(doc, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handlePostConfig() {
  sendCorsHeaders();
  if (!_server.hasArg(F("plain"))) {
    _server.send(400, F("application/json"), F("{\"error\":\"Missing JSON payload in body\"}"));
    return;
  }

  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, _server.arg(F("plain")));
  if (err) {
    _server.send(400, F("application/json"), F("{\"error\":\"Malformed JSON syntax\"}"));
    return;
  }

  JsonObject root = doc.as<JsonObject>();
  bool updated = calibrationManager.updateFromJson(root);

  StaticJsonDocument<256> resp;
  resp["success"] = updated;
  resp["message"] = updated ? "Calibration updated and saved to non-volatile storage" : "No parameters modified";

  String res;
  serializeJson(resp, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleCommand() {
  sendCorsHeaders();
  if (!_server.hasArg(F("plain"))) {
    _server.send(400, F("application/json"), F("{\"error\":\"Missing JSON command body\"}"));
    return;
  }

  StaticJsonDocument<384> doc;
  DeserializationError err = deserializeJson(doc, _server.arg(F("plain")));
  if (err) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid JSON format\"}"));
    return;
  }

  const char* cmd = doc["command"] | "";
  StaticJsonDocument<256> resp;

  g_dev1LastHeartbeatMs = millis();

  if (!doc["message"].isNull() || !doc["speed"].isNull() || !doc["fontSize"].isNull() || !doc["align"].isNull()) {
    if (!doc["message"].isNull()) {
      String msg = doc["message"].as<String>();
      msg.trim();
      if (msg.length() > 160) msg = msg.substring(0, 160);
      if (msg.length() > 0) g_dev1NoticeMsg = msg;
    }
    if (!doc["speed"].isNull()) g_dev1NoticeSpeed = constrain(doc["speed"].as<int>(), 0, 6);
    if (!doc["fontSize"].isNull()) g_dev1NoticeFont = constrain(doc["fontSize"].as<int>(), 1, 3);
    if (!doc["align"].isNull()) g_dev1NoticeAlign = doc["align"].as<String>();
    g_dev1NoticeDirty = true;
    triggerDev1BuzzerChirp(70);
    resp["success"] = true;
    resp["active_message"] = g_dev1NoticeMsg;
  } else if (strcmp(cmd, "buzzer_mute") == 0) {
    g_dev1BuzzerMuted = true;
    g_dev1BuzzerActive = false;
    digitalWrite(PIN_BUZZER, LOW);
    resp["success"] = true;
    resp["buzzerMuted"] = true;
  } else if (strcmp(cmd, "buzzer_unmute") == 0) {
    g_dev1BuzzerMuted = false;
    triggerDev1BuzzerChirp(60);
    resp["success"] = true;
    resp["buzzerMuted"] = false;
  } else if (strcmp(cmd, "buzzer_test") == 0) {
    g_dev1BuzzerMuted = false;
    triggerDev1BuzzerChirp(180);
    resp["success"] = true;
    resp["buzzerTest"] = true;
  } else if (!doc["smokeThreshold"].isNull()) {
    g_dev1SmokeThreshold = constrain(doc["smokeThreshold"].as<int>(), 100, 1000);
    telemetryManager.data.smokeThresholdPpm = g_dev1SmokeThreshold;
    telemetryManager.data.smokeAlarmActive = telemetryManager.data.flameDetected || (telemetryManager.data.smokePpm >= (float)g_dev1SmokeThreshold);
    resp["success"] = true;
    resp["smokeThreshold"] = g_dev1SmokeThreshold;
  } else if (strcmp(cmd, "radar_sweep_enable") == 0) {
    sensorManager.setRadarSweepEnabled(true);
    resp["success"] = true;
    resp["action"] = "Radar sweep enabled";
  } else if (strcmp(cmd, "radar_sweep_disable") == 0) {
    sensorManager.setRadarSweepEnabled(false);
    resp["success"] = true;
    resp["action"] = "Radar sweep disabled";
  } else if (strcmp(cmd, "radar_ping") == 0) {
    sensorManager.triggerManualRadarPing();
    resp["success"] = true;
    resp["action"] = "Manual ultrasonic ping executed";
  } else if (strcmp(cmd, "flow_reset_total") == 0) {
    sensorManager.resetFlowTotal();
    resp["success"] = true;
    resp["action"] = "Flow volume counter reset to 0 Liters";
  } else if (strcmp(cmd, "calibration_reset") == 0) {
    calibrationManager.resetToDefaults();
    resp["success"] = true;
    resp["action"] = "Sensor calibration reset to factory profile";
  } else {
    _server.send(400, F("application/json"), F("{\"error\":\"Unknown command. Valid: radar_sweep_enable, radar_sweep_disable, radar_ping, flow_reset_total, calibration_reset\"}"));
    return;
  }

  String res;
  serializeJson(resp, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleNotFound() {
  sendCorsHeaders();
  _server.send(404, F("application/json"), F("{\"error\":\"Not Found\",\"deviceId\":\"" DEVICE_ID "\"}"));
}
