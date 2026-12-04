#include "web_server_manager.h"
#include <ArduinoJson.h>

DashboardConnectionManager connectionManager;

DashboardConnectionManager::DashboardConnectionManager()
  : _server(WEB_SERVER_PORT),
    _isStation(false),
    _activeIp("192.168.4.1"),
    _activeProject(0),
    _activeClientId(""),
    _lastHeartbeatMs(0),
    _lastWifiCheckMs(0)
{
}

void DashboardConnectionManager::begin() {
  connectWifi();
  if (MDNS.begin(MDNS_HOSTNAME)) {
    MDNS.addService("http", "tcp", WEB_SERVER_PORT);
  }
  setupRoutes();
  _server.begin();
  Serial.print(F("[HTTP] Server started on http://"));
  Serial.println(_activeIp);
}

void DashboardConnectionManager::connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);
  Serial.print(F("[WIFI] Connecting to "));
  Serial.println(DEFAULT_WIFI_SSID);

  unsigned long start = millis();
  uint8_t step = 0;
  while (WiFi.status() != WL_CONNECTED && (millis() - start < WIFI_CONNECT_TIMEOUT_MS)) {
    oledRenderer.showWifiConnecting(DEFAULT_WIFI_SSID, step++);
    delay(350);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    _isStation = true;
    _activeIp = WiFi.localIP().toString();
    Serial.print(F("[WIFI] STA Connected. IP: "));
    Serial.println(_activeIp);
  } else {
    startApFallback();
  }
}

void DashboardConnectionManager::startApFallback() {
  _isStation = false;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  _activeIp = WiFi.softAPIP().toString();
  Serial.print(F("[WIFI] Fallback AP Active: "));
  Serial.print(AP_SSID);
  Serial.print(F(" | IP: "));
  Serial.println(_activeIp);
}

void DashboardConnectionManager::update() {
#if defined(ESP8266)
  MDNS.update();
#endif
  _server.handleClient();

  unsigned long now = millis();

  // Wi-Fi STA drop recovery
  if (_isStation && (now - _lastWifiCheckMs >= WIFI_RECONNECT_INTERVAL)) {
    _lastWifiCheckMs = now;
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println(F("[WIFI] Connection lost. Reconnecting..."));
      oledRenderer.showWifiDisconnected();
      WiFi.reconnect();
    } else {
      String curIp = WiFi.localIP().toString();
      if (curIp != _activeIp && curIp != "0.0.0.0") {
        _activeIp = curIp;
        oledRenderer.setNetworkInfo(_activeIp, true);
      }
    }
  }

  // Dashboard inactivity watchdog -> cleanly release OLED back to Waiting + IP screen
  if (_activeProject != 0 && (now - _lastHeartbeatMs > DASHBOARD_TIMEOUT_MS)) {
    Serial.println(F("[SESSION] Dashboard heartbeat timeout. Releasing OLED to Waiting screen."));
    _activeProject = 0;
    _activeClientId = "";
    projectHandler.deactivateCurrentProject();
    oledRenderer.showDashboardDisconnected();
  }
}

void DashboardConnectionManager::sendCors() {
  _server.sendHeader(F("Access-Control-Allow-Origin"), F("*"));
  _server.sendHeader(F("Access-Control-Allow-Methods"), F("GET, POST, OPTIONS"));
  _server.sendHeader(F("Access-Control-Allow-Headers"), F("Content-Type, Accept, Authorization, X-Requested-With"));
  _server.sendHeader(F("Access-Control-Allow-Private-Network"), F("true"));
}

void DashboardConnectionManager::handleOptions() {
  sendCors();
  _server.send(204);
}

void DashboardConnectionManager::setupRoutes() {
  _server.onNotFound([this]() {
    if (_server.method() == HTTP_OPTIONS) handleOptions();
    else { sendCors(); _server.send(404, F("application/json"), F("{\"error\":\"Endpoint not found\"}")); }
  });

  _server.on("/", HTTP_GET, [this]() { handleRoot(); });
  _server.on("/api/health", HTTP_GET, [this]() { handleHealth(); });
  _server.on("/api/device", HTTP_GET, [this]() { handleDevice(); });
  _server.on("/api/project/select", HTTP_POST, [this]() { handleProjectSelect(); });
  _server.on("/api/project/disconnect", HTTP_POST, [this]() { handleProjectDisconnect(); });
  _server.on("/api/readings", HTTP_GET, [this]() { handleReadings(); });
  _server.on("/api/config", HTTP_GET, [this]() { handleConfig(); });
  _server.on("/api/config", HTTP_POST, [this]() { handleConfig(); });
  _server.on("/api/command", HTTP_POST, [this]() { handleCommand(); });

  // Legacy actuator endpoints (P16-P24)
  _server.on("/api/relay", HTTP_POST, [this]() { handleLegacyRelay(); });
  _server.on("/api/all", HTTP_POST, [this]() { handleLegacyAllRelays(); });
  _server.on("/api/speed", HTTP_POST, [this]() { handleLegacySpeed(); });
  _server.on("/api/control", HTTP_POST, [this]() { handleLegacyControl(); });
  _server.on("/api/door", HTTP_POST, [this]() { handleLegacyDoor(); });
  _server.on("/api/angle", HTTP_POST, [this]() { handleLegacyAngle(); });
  _server.on("/api/motor", HTTP_POST, [this]() { handleLegacyMotor(); });
  _server.on("/api/move", HTTP_POST, [this]() { handleLegacyMove(); });
  _server.on("/api/actuators", HTTP_POST, [this]() { handleLegacyActuators(); });
}

void DashboardConnectionManager::handleRoot() {
  sendCors();
  String html = F("<!DOCTYPE html><html><head><meta charset='utf-8'><title>TechIoTWarriors Smart OLED Lab</title>"
                  "<style>body{font-family:sans-serif;padding:24px;background:#f8fafc;color:#0f172a;max-width:700px;margin:auto;}"
                  "h1{color:#0284c7;}.card{background:#fff;padding:16px 20px;border-radius:10px;border:1px solid #e2e8f0;margin-bottom:16px;}"
                  "code{background:#e2e8f0;padding:2px 6px;border-radius:4px;}</style></head><body>"
                  "<h1>TechIoTWarriors &middot; Unified Smart OLED Lab</h1><div class='card'>"
                  "<p><strong>Board:</strong> " BOARD_ARCH_NAME "</p>"
                  "<p><strong>Firmware:</strong> v" FIRMWARE_VERSION "</p>"
                  "<p><strong>IP Address:</strong> ");
  html += _activeIp;
  html += F("</p><p><strong>Active Project:</strong> ");
  html += (_activeProject == 0) ? String("Waiting for Dashboard") : String(_activeProject);
  html += F("</p><p><strong>Supported Projects:</strong> 01 to 36 (All Dashboards)</p></div></body></html>");
  _server.send(200, F("text/html"), html);
}

void DashboardConnectionManager::handleHealth() {
  sendCors();
  JsonDocument doc;
  doc["status"] = "ok";
  doc["deviceId"] = DEVICE_ID;
  doc["architecture"] = BOARD_ARCH_NAME;
  doc["ip"] = _activeIp;
  doc["activeProject"] = _activeProject;
  doc["uptimeSeconds"] = millis() / 1000;
  doc["freeHeap"] = ESP.getFreeHeap();
  doc["oledReady"] = oledRenderer.isReady();
  String out; serializeJson(doc, out);
  _server.send(200, F("application/json"), out);
}

void DashboardConnectionManager::handleDevice() {
  sendCors();
  JsonDocument doc;
  doc["deviceId"] = DEVICE_ID;
  doc["architecture"] = BOARD_ARCH_NAME;
  doc["firmwareVersion"] = FIRMWARE_VERSION;
  doc["ip"] = _activeIp;
  doc["supportsAllProjects"] = true;
  doc["activeProject"] = _activeProject;
  doc["totalProjects"] = TOTAL_LAB_PROJECTS;

  JsonArray projs = doc["supportedProjects"].to<JsonArray>();
  for (uint8_t i = 0; i < TOTAL_LAB_PROJECTS; i++) {
    projs.add(PROJECT_REGISTRY[i].slug);
  }
  String out; serializeJson(doc, out);
  _server.send(200, F("application/json"), out);
}

void DashboardConnectionManager::handleProjectSelect() {
  sendCors();
  if (!_server.hasArg("plain")) {
    _server.send(400, F("application/json"), F("{\"error\":\"Missing JSON body\"}"));
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, _server.arg("plain"))) {
    _server.send(400, F("application/json"), F("{\"error\":\"Malformed JSON\"}"));
    return;
  }

  uint8_t projNum = 0;
  if (!doc["projectNumber"].isNull()) {
    int n = doc["projectNumber"].as<int>();
    if (n >= 1 && n <= TOTAL_LAB_PROJECTS) projNum = (uint8_t)n;
  }
  if (projNum == 0 && !doc["projectId"].isNull()) {
    projNum = parseProjectIdentifier(doc["projectId"].as<String>());
  }

  if (projNum < 1 || projNum > TOTAL_LAB_PROJECTS) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid project ID. Must be 01..36.\"}"));
    return;
  }

  _activeProject = projNum;
  _activeClientId = doc["clientId"] | "";
  _lastHeartbeatMs = millis();

  projectHandler.activateProject(_activeProject);
  oledRenderer.setActiveProject(_activeProject);

  JsonDocument resp;
  resp["success"] = true;
  resp["activeProject"] = _activeProject;
  const ProjectMeta* meta = getProjectMeta(_activeProject);
  resp["projectSlug"] = meta ? meta->slug : "";
  resp["clientId"] = _activeClientId;
  String out; serializeJson(resp, out);
  _server.send(200, F("application/json"), out);
}

void DashboardConnectionManager::handleProjectDisconnect() {
  sendCors();
  String reqClient = "";
  if (_server.hasArg("plain")) {
    JsonDocument doc;
    if (!deserializeJson(doc, _server.arg("plain"))) {
      reqClient = doc["clientId"] | "";
    }
  }
  if (_activeClientId.length() == 0 || reqClient.length() == 0 || reqClient == _activeClientId) {
    _activeProject = 0;
    _activeClientId = "";
    projectHandler.deactivateCurrentProject();
    oledRenderer.showDashboardDisconnected();
  }
  _server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":0}"));
}

void DashboardConnectionManager::handleReadings() {
  sendCors();
  uint8_t reqProj = _activeProject;
  if (_server.hasArg("project")) reqProj = parseProjectIdentifier(_server.arg("project"));
  else if (_server.hasArg("p")) reqProj = parseProjectIdentifier(_server.arg("p"));
  else if (_server.hasArg("id")) reqProj = parseProjectIdentifier(_server.arg("id"));

  if (reqProj < 1 || reqProj > TOTAL_LAB_PROJECTS) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid or missing project ID (01..36).\"}"));
    return;
  }

  String reqClient = _server.hasArg("clientId") ? _server.arg("clientId") : "";

  // Enforce single active project ownership across tabs
  if (_activeProject != 0 && _activeProject != reqProj) {
    if (_server.hasArg("select") && _server.arg("select") == "1") {
      _activeProject = reqProj;
      _activeClientId = reqClient;
      projectHandler.activateProject(_activeProject);
      oledRenderer.setActiveProject(_activeProject);
    } else {
      JsonDocument conflict;
      conflict["sessionConflict"] = true;
      conflict["activeProject"] = _activeProject;
      conflict["error"] = String("OLED is currently displaying Project ") + String(_activeProject) + ". Click Connect to switch OLED.";
      String out; serializeJson(conflict, out);
      _server.send(200, F("application/json"), out);
      return;
    }
  }

  if (_activeProject == 0) {
    _activeProject = reqProj;
    _activeClientId = reqClient;
    projectHandler.activateProject(_activeProject);
    oledRenderer.setActiveProject(_activeProject);
  }

  _lastHeartbeatMs = millis();

  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  projectHandler.serializeProjectReadings(reqProj, root);
  String out; serializeJson(doc, out);
  _server.send(200, F("application/json"), out);
}

void DashboardConnectionManager::handleConfig() {
  sendCors();
  if (_server.method() == HTTP_POST && _server.hasArg("plain")) {
    JsonDocument doc;
    if (!deserializeJson(doc, _server.arg("plain"))) {
      if (!doc["flowCalFactor"].isNull()) {
        projectHandler.setFlowCalibration(doc["flowCalFactor"].as<float>());
      }
    }
  }
  JsonDocument resp;
  resp["success"] = true;
  resp["flowCalFactor"] = projectHandler.cal.flowCalFactor;
  resp["tankHeightCm"] = projectHandler.cal.tankHeightCm;
  resp["tankCapacityL"] = projectHandler.cal.tankCapacityL;
  String out; serializeJson(resp, out);
  _server.send(200, F("application/json"), out);
}

void DashboardConnectionManager::handleCommand() {
  sendCors();
  if (!_server.hasArg("plain")) {
    _server.send(400, F("application/json"), F("{\"error\":\"Missing JSON body\"}"));
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, _server.arg("plain"))) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid JSON syntax\"}"));
    return;
  }

  uint8_t cmdProj = 0;
  if (!doc["projectNumber"].isNull()) cmdProj = (uint8_t)doc["projectNumber"].as<int>();
  else if (!doc["projectId"].isNull()) cmdProj = parseProjectIdentifier(doc["projectId"].as<String>());
  else if (!doc["project_id"].isNull()) cmdProj = parseProjectIdentifier(doc["project_id"].as<String>());

  if (_activeProject != 0 && cmdProj != 0 && cmdProj != _activeProject) {
    _server.send(409, F("application/json"), F("{\"success\":false,\"error\":\"Command rejected: another project currently owns the OLED.\"}"));
    return;
  }

  _lastHeartbeatMs = millis();
  const char* cmd = doc["command"] | "";

  if (!doc["message"].isNull() || !doc["speed"].isNull() || !doc["fontSize"].isNull() || !doc["align"].isNull()) {
    if (_activeProject == 12 || _activeProject == 35 || cmdProj == 12 || cmdProj == 35) {
      String msg = doc["message"] | "";
      int spd = doc["speed"].isNull() ? -1 : doc["speed"].as<int>();
      int fsz = doc["fontSize"].isNull() ? -1 : doc["fontSize"].as<int>();
      String aln = doc["align"] | "";
      projectHandler.setNotice(msg, spd, fsz, aln);
      oledRenderer.notifyNoticeChanged();
    }
  }

  if (!doc["flowCalFactor"].isNull()) projectHandler.setFlowCalibration(doc["flowCalFactor"].as<float>());
  if (!doc["smokeThreshold"].isNull()) projectHandler.setSmokeThreshold(doc["smokeThreshold"].as<int>());
  if (strcmp(cmd, "flow_reset") == 0) projectHandler.resetFlowTotalizer();
  if (strcmp(cmd, "visitor_reset") == 0) projectHandler.resetVisitors();
  if (strcmp(cmd, "relay_set") == 0) projectHandler.setRelay(doc["channel"] | 0, doc["state"] | false);
  if (!doc["armed"].isNull()) projectHandler.setAlarmArmed(doc["armed"].as<bool>());
  if (!doc["siren"].isNull()) projectHandler.setSiren(doc["siren"].as<bool>());
  if (!doc["barrierOpen"].isNull()) projectHandler.setBarrier(doc["barrierOpen"].as<bool>());
  if (!doc["lidOpen"].isNull()) projectHandler.setDustbinLid(doc["lidOpen"].as<bool>());
  if (!doc["doorUnlocked"].isNull()) projectHandler.setDoorLock(doc["doorUnlocked"].as<bool>());

  JsonDocument resp;
  resp["success"] = true;
  resp["activeProject"] = _activeProject;
  resp["active_message"] = projectHandler.data.noticeMessage;
  String out; serializeJson(resp, out);
  _server.send(200, F("application/json"), out);
}

void DashboardConnectionManager::handleLegacyRelay() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    projectHandler.setRelay(doc["channel"] | 0, doc["state"] | false);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacyAllRelays() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    projectHandler.setAllRelays(doc["state"] | false);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacySpeed() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    projectHandler.setFanPwm(doc["speed"] | 0);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacyControl() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    projectHandler.setRelay(6, doc["fanOn"] | false);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacyDoor() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    String cmd = doc["command"] | "";
    projectHandler.setServoTarget((cmd == "open") ? 90 : 0);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacyAngle() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    projectHandler.setServoTarget(doc["angle"] | 90);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacyMotor() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    String dirStr = doc["direction"] | "stop";
    int dir = (dirStr == "forward" || dirStr == "cw") ? 1 : ((dirStr == "reverse" || dirStr == "ccw") ? -1 : 0);
    projectHandler.setMotorState(doc["speed"] | 0, dir);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacyMove() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    projectHandler.setStepperTarget(doc["target"] | 0);
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}

void DashboardConnectionManager::handleLegacyActuators() {
  sendCors();
  JsonDocument doc;
  if (!deserializeJson(doc, _server.arg("plain"))) {
    if (!doc["fanOn"].isNull()) projectHandler.setRelay(6, doc["fanOn"].as<bool>());
    if (!doc["pumpOn"].isNull()) projectHandler.setRelay(7, doc["pumpOn"].as<bool>());
    _lastHeartbeatMs = millis();
  }
  _server.send(200, F("application/json"), F("{\"success\":true}"));
}
