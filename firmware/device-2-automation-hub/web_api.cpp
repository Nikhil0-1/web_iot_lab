#include "web_api.h"
#include <ArduinoJson.h>

WebApiServer webApiServer;

extern uint8_t g_dev2ActiveProject;
extern String g_dev2ActiveClientId;
extern unsigned long g_dev2LastHeartbeatMs;

static uint8_t parseHub2ProjId(const String& idRaw) {
  String id = idRaw;
  id.trim();
  id.toLowerCase();
  if (id.length() == 0) return 0;
  int numeric = id.toInt();
  if (numeric >= 13 && numeric <= 24) return (uint8_t)numeric;
  if (id.startsWith("13") || id.indexOf("plant") >= 0) return 13;
  if (id.startsWith("14") || id.indexOf("tank") >= 0) return 14;
  if (id.startsWith("15") || id.indexOf("street") >= 0) return 15;
  if (id.startsWith("16") || id.indexOf("home") >= 0) return 16;
  if (id.startsWith("17") || id.indexOf("fan-speed") >= 0 || id == "fan-controller") return 17;
  if (id.startsWith("18") || id.indexOf("exhaust") >= 0) return 18;
  if (id.startsWith("19") || id.indexOf("door") >= 0) return 19;
  if (id.startsWith("20") || id.indexOf("servo") >= 0) return 20;
  if (id.startsWith("21") || id.indexOf("dc-motor") >= 0) return 21;
  if (id.startsWith("22") || id.indexOf("stepper") >= 0) return 22;
  if (id.startsWith("23") || id.indexOf("relay") >= 0) return 23;
  if (id.startsWith("24") || id.indexOf("greenhouse") >= 0) return 24;
  return 0;
}

WebApiServer::WebApiServer() : _server(WEB_SERVER_PORT) {}

void WebApiServer::begin() {
  setupRoutes();
  _server.begin();
  Serial.println(F("[HTTP] Automation Hub Web API online on port 80."));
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
  _server.on(F("/api/actuators"), HTTP_GET, [this]() { handleActuators(); });
  _server.on(F("/api/readings"), HTTP_GET, [this]() { handleReadings(); });
  _server.on(F("/api/project/select"), HTTP_POST, [this]() { handleProjectSelect(); });
  _server.on(F("/api/project/disconnect"), HTTP_POST, [this]() { handleProjectDisconnect(); });

  _server.on(F("/api/command"), HTTP_POST, [this]() { handleCommand(); });
  _server.on(F("/api/relay"), HTTP_POST, [this]() { handleLegacyRelay(); });
  _server.on(F("/api/all"), HTTP_POST, [this]() { handleLegacyAllRelays(); });
  _server.on(F("/api/speed"), HTTP_POST, [this]() { handleLegacyFanSpeed(); });
  _server.on(F("/api/control"), HTTP_POST, [this]() { handleLegacyExhaustControl(); });
  _server.on(F("/api/door"), HTTP_POST, [this]() { handleLegacyDoor(); });
  _server.on(F("/api/angle"), HTTP_POST, [this]() { handleLegacyServoAngle(); });
  _server.on(F("/api/motor"), HTTP_POST, [this]() { handleLegacyDcMotor(); });
  _server.on(F("/api/move"), HTTP_POST, [this]() { handleLegacyStepperMove(); });
  _server.on(F("/api/actuators"), HTTP_POST, [this]() { handleLegacyGreenhouseActuators(); });
  _server.on(F("/api/project/select"), HTTP_OPTIONS, [this]() { handleOptions(); });
  _server.on(F("/api/project/disconnect"), HTTP_OPTIONS, [this]() { handleOptions(); });
  _server.on(F("/api/command"), HTTP_OPTIONS, [this]() { handleOptions(); });

  _server.onNotFound([this]() {
    if (_server.method() == HTTP_OPTIONS) handleOptions();
    else handleNotFound();
  });
}

void WebApiServer::handleRoot() {
  sendCorsHeaders();
  String html = F("<!DOCTYPE html><html><head><meta charset='utf-8'><title>Device 2 — Automation Hub</title>"
                  "<style>body{font-family:sans-serif;padding:24px;background:#f8fafc;color:#0f172a;max-width:700px;margin:auto;}"
                  "h1{color:#2563eb;}a{color:#2563eb;text-decoration:none;}a:hover{text-decoration:underline;}"
                  ".card{background:#fff;padding:16px 20px;border-radius:10px;border:1px solid #e2e8f0;margin-bottom:16px;}"
                  "code{background:#e2e8f0;padding:2px 6px;border-radius:4px;font-size:0.9em;}"
                  ".badge{background:#ecfdf5;color:#059669;padding:4px 8px;border-radius:4px;font-weight:bold;font-size:0.85em;}"
                  "</style></head><body>"
                  "<h1>Tech IoT Warriors &middot; Automation Hub (Device 2)</h1>"
                  "<div class='card'>"
                  "<p><strong>Device ID:</strong> esp8266-automation-hub-02</p>"
                  "<p><strong>Safety State:</strong> <span class='badge'>");
  html += safetyManager.getStateString();
  html += F("</span></p>"
            "<p><strong>Network:</strong> ");
  html += wifiManager.getModeString();
  html += F(" &bull; IP: ");
  html += wifiManager.getIpAddress();
  html += F("</p>"
            "<p><strong>Supported Projects:</strong> 13 to 24 (Category B: Automation &amp; Actuators)</p>"
            "</div>"
            "<div class='card'><h3>Active API Endpoints</h3><ul>"
            "<li><a href='/api/health'><code>/api/health</code></a> &mdash; Liveness &amp; safety watchdog state</li>"
            "<li><a href='/api/device'><code>/api/device</code></a> &mdash; Hardware metadata</li>"
            "<li><a href='/api/telemetry'><code>/api/telemetry</code></a> &mdash; Full 12-actuator telemetry snapshot</li>"
            "<li><a href='/api/actuators'><code>/api/actuators</code></a> &mdash; Detailed channel status list</li>"
            "<li><a href='/api/readings?project=13'><code>/api/readings?project=13</code></a> &mdash; Specific project status</li>"
            "<li><code>POST /api/command</code> &mdash; Control relays, PWM, DC motor, stepper, servo</li>"
            "</ul></div>"
            "</body></html>");
  _server.send(200, F("text/html"), html);
}

void WebApiServer::handleHealth() {
  sendCorsHeaders();
  StaticJsonDocument<256> doc;
  doc["status"] = safetyManager.isEStopActive() ? "estop" : "ok";
  doc["deviceId"] = DEVICE_ID;
  doc["uptime"] = millis() / 1000;
  doc["safetyState"] = safetyManager.getStateString();
  doc["estopActive"] = safetyManager.isEStopActive();
  doc["freeHeap"] = ESP.getFreeHeap();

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
  doc["category"] = "B";
  doc["totalProjects"] = 12;
  doc["activeProject"] = g_dev2ActiveProject;

  JsonArray projs = doc.createNestedArray("supportedProjects");
  const char* ids[] = {
    "13-automatic-plant-watering", "14-smart-water-tank-controller", "15-smart-street-light",
    "16-wifi-home-automation", "17-fan-speed-controller", "18-smart-exhaust-fan",
    "19-automatic-door-controller", "20-servo-motor-web-control", "21-dc-motor-control-panel",
    "22-stepper-motor-controller", "23-relay-control-dashboard", "24-smart-greenhouse-automation"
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

void WebApiServer::handleActuators() {
  sendCorsHeaders();
  DynamicJsonDocument doc(1536);
  JsonArray arr = doc.createNestedArray("actuators");
  telemetryManager.serializeActuatorsStatus(arr);

  doc["deviceId"] = DEVICE_ID;
  doc["safetyState"] = safetyManager.getStateString();
  doc["estopActive"] = safetyManager.isEStopActive();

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
  if (n == 0 && !doc["projectId"].isNull()) n = parseHub2ProjId(doc["projectId"].as<String>());
  if (n < 13 || n > 24) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid project for Device 2 (13..24)\"}"));
    return;
  }
  g_dev2ActiveProject = n;
  g_dev2ActiveClientId = doc["clientId"] | "";
  g_dev2LastHeartbeatMs = millis();

  StaticJsonDocument<192> resp;
  resp["success"] = true;
  resp["activeProject"] = g_dev2ActiveProject;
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
  if (g_dev2ActiveClientId.length() == 0 || reqClient.length() == 0 || reqClient == g_dev2ActiveClientId) {
    g_dev2ActiveProject = 0;
    g_dev2ActiveClientId = "";
  }
  _server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":0}"));
}

void WebApiServer::handleReadings() {
  sendCorsHeaders();

  int projectNum = g_dev2ActiveProject >= 13 ? g_dev2ActiveProject : 13;
  if (_server.hasArg(F("project"))) {
    uint8_t p = parseHub2ProjId(_server.arg(F("project")));
    if (p > 0) projectNum = p;
  } else if (_server.hasArg(F("p"))) {
    uint8_t p = parseHub2ProjId(_server.arg(F("p")));
    if (p > 0) projectNum = p;
  } else if (_server.hasArg(F("id"))) {
    uint8_t p = parseHub2ProjId(_server.arg(F("id")));
    if (p > 0) projectNum = p;
  }

  if (projectNum < 13 || projectNum > 24) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid project index. Device 2 handles projects 13 to 24.\"}"));
    return;
  }

  if (g_dev2ActiveProject != 0 && g_dev2ActiveProject != projectNum) {
    StaticJsonDocument<256> conflict;
    conflict["sessionConflict"] = true;
    conflict["activeProject"] = g_dev2ActiveProject;
    conflict["error"] = String("OLED is currently displaying Project ") + String(g_dev2ActiveProject) + ". Click Connect to switch OLED.";
    String out; serializeJson(conflict, out);
    _server.send(200, F("application/json"), out);
    return;
  }
  if (g_dev2ActiveProject == 0) {
    g_dev2ActiveProject = (uint8_t)projectNum;
    g_dev2ActiveClientId = _server.hasArg(F("clientId")) ? _server.arg(F("clientId")) : "";
  }
  g_dev2LastHeartbeatMs = millis();

  StaticJsonDocument<512> doc;
  JsonObject root = doc.to<JsonObject>();
  telemetryManager.serializeProject(projectNum, root);

  String res;
  serializeJson(doc, res);
  _server.send(200, F("application/json"), res);
}

void WebApiServer::handleCommand() {
  sendCorsHeaders();

  if (!_server.hasArg(F("plain"))) {
    _server.send(400, F("application/json"), F("{\"error\":\"Missing JSON command body\"}"));
    return;
  }

  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, _server.arg(F("plain")));
  if (err) {
    _server.send(400, F("application/json"), F("{\"error\":\"Invalid JSON format\"}"));
    return;
  }

  // Any valid command acts as a heartbeat to keep the communication watchdog fed
  safetyManager.registerHeartbeat();
  g_dev2LastHeartbeatMs = millis();

  const char* cmd = doc["command"] | "";
  StaticJsonDocument<256> resp;
  bool success = false;

  // 1. Emergency Stop controls
  if (strcmp(cmd, "estop_trigger") == 0) {
    const char* reason = doc["reason"] | "User Emergency Stop Clicked";
    safetyManager.triggerEmergencyStop(reason);
    actuatorManager.emergencyAllStop();
    resp["success"] = true;
    resp["action"] = "EMERGENCY_STOP_ACTIVE";
    success = true;
  }
  else if (strcmp(cmd, "estop_clear") == 0) {
    safetyManager.clearEmergencyStop();
    resp["success"] = true;
    resp["action"] = "EMERGENCY_STOP_CLEARED";
    success = true;
  }
  else if (strcmp(cmd, "heartbeat") == 0) {
    resp["success"] = true;
    resp["watchdog"] = "RESET";
    success = true;
  }

  // 2. Actuator Commands (Blocked if E-Stop is active)
  else if (safetyManager.isEStopActive()) {
    resp["success"] = false;
    resp["error"] = "Command blocked: Emergency Stop or Watchdog Timeout is active!";
    resp["reason"] = safetyManager.getEStopReason();
    String res;
    serializeJson(resp, res);
    _server.send(403, F("application/json"), res);
    return;
  }

  else if (strcmp(cmd, "relay_set") == 0) {
    uint8_t ch = doc["channel"] | 255;
    bool state = doc["state"] | false;
    if (ch < 8) {
      success = actuatorManager.setRelay(ch, state);
      resp["success"] = success;
      resp["channel"] = ch;
      resp["state"] = state;
    } else {
      resp["error"] = "Channel must be 0 to 7";
    }
  }

  else if (strcmp(cmd, "dc_motor_set") == 0) {
    int speed = doc["speed"] | 0;
    int dir = doc["direction"] | 0;
    success = actuatorManager.setDcMotor(speed, dir);
    resp["success"] = success;
    resp["speed"] = speed;
    resp["direction"] = dir;
  }

  else if (strcmp(cmd, "fan_speed_set") == 0) {
    int pwm = doc["pwm"] | 0;
    success = actuatorManager.setFanSpeedPwm(pwm);
    resp["success"] = success;
    resp["pwm"] = pwm;
  }

  else if (strcmp(cmd, "street_light_set") == 0) {
    int pwm = doc["pwm"] | 0;
    success = actuatorManager.setStreetLightPwm(pwm);
    resp["success"] = success;
    resp["pwm"] = pwm;
  }

  else if (strcmp(cmd, "servo_set") == 0) {
    int angle = doc["angle"] | 90;
    success = actuatorManager.setServoAngle(angle);
    resp["success"] = success;
    resp["angle"] = angle;
  }

  else if (strcmp(cmd, "door_set") == 0) {
    bool open = doc["open"] | false;
    success = actuatorManager.setDoorState(open);
    resp["success"] = success;
    resp["doorOpen"] = open;
  }

  else if (strcmp(cmd, "stepper_step") == 0) {
    int steps = doc["steps"] | 0;
    int delayUs = doc["delayUs"] | 800;
    success = actuatorManager.moveStepper(steps, delayUs);
    resp["success"] = success;
    resp["steps"] = steps;
  }

  else {
    _server.send(400, F("application/json"), F("{\"error\":\"Unrecognized automation command\"}"));
    return;
  }

  String res;
  serializeJson(resp, res);
  _server.send(success ? 200 : 400, F("application/json"), res);
}

static bool parseLegacyJson(ESP8266WebServer& srv, StaticJsonDocument<512>& doc) {
  if (!srv.hasArg(F("plain"))) {
    srv.send(400, F("application/json"), F("{\"error\":\"Missing JSON body\"}"));
    return false;
  }
  if (deserializeJson(doc, srv.arg(F("plain")))) {
    srv.send(400, F("application/json"), F("{\"error\":\"Invalid JSON\"}"));
    return false;
  }
  safetyManager.registerHeartbeat();
  g_dev2LastHeartbeatMs = millis();
  return true;
}

void WebApiServer::handleLegacyRelay() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  uint8_t ch = doc["channel"] | 255;
  bool st = doc["state"] | false;
  if (g_dev2ActiveProject == 0) g_dev2ActiveProject = 23;
  bool ok = (!safetyManager.isEStopActive() && ch < 8) ? actuatorManager.setRelay(ch, st) : false;
  _server.send(ok ? 200 : 400, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyAllRelays() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  bool st = doc["state"] | false;
  if (g_dev2ActiveProject == 0) g_dev2ActiveProject = 16;
  bool ok = !safetyManager.isEStopActive();
  if (ok) {
    uint8_t startCh = (g_dev2ActiveProject == 16) ? RELAY_CH_HOME_LIVING : 0;
    uint8_t endCh = (g_dev2ActiveProject == 16) ? RELAY_CH_HOME_APPLIANCE : 7;
    for (uint8_t i = startCh; i <= endCh; i++) actuatorManager.setRelay(i, st);
  }
  _server.send(ok ? 200 : 403, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyFanSpeed() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  int speed = doc["speed"] | 0;
  int pwm = (speed <= 100) ? map(constrain(speed, 0, 100), 0, 100, 0, 1023) : constrain(speed, 0, 1023);
  g_dev2ActiveProject = 17;
  bool ok = actuatorManager.setFanSpeedPwm(pwm);
  _server.send(ok ? 200 : 403, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyExhaustControl() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  bool fanOn = doc["fanOn"] | false;
  g_dev2ActiveProject = 18;
  bool ok = !safetyManager.isEStopActive() && actuatorManager.setRelay(RELAY_CH_EXHAUST_FAN, fanOn);
  _server.send(ok ? 200 : 403, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyDoor() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  const char* cmdStr = doc["command"] | "";
  bool open = doc["open"] | (strcmp(cmdStr, "OPEN") == 0);
  g_dev2ActiveProject = 19;
  bool ok = actuatorManager.setDoorState(open);
  _server.send(ok ? 200 : 403, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyServoAngle() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  int angle = doc["angle"] | 90;
  g_dev2ActiveProject = 20;
  bool ok = actuatorManager.setServoAngle(angle);
  _server.send(ok ? 200 : 400, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyDcMotor() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  int speed = doc["speed"] | 0;
  int pwm = (speed <= 100) ? map(constrain(speed, 0, 100), 0, 100, 0, 1023) : constrain(speed, 0, 1023);
  int dirVal = 0;
  if (doc["direction"].is<const char*>()) {
    const char* ds = doc["direction"];
    if (strcmp(ds, "FORWARD") == 0) dirVal = 1;
    else if (strcmp(ds, "REVERSE") == 0) dirVal = -1;
    else dirVal = 0;
  } else {
    dirVal = doc["direction"] | 0;
  }
  g_dev2ActiveProject = 21;
  bool ok = actuatorManager.setDcMotor(pwm, dirVal);
  _server.send(ok ? 200 : 403, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyStepperMove() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  long target = doc["target"] | 0L;
  int speed = doc["speed"] | 500;
  int delayUs = constrain(1000000 / max(speed, 50), 400, 5000);
  long delta = target - actuatorManager.state.stepperCurrentPos;
  g_dev2ActiveProject = 22;
  bool ok = actuatorManager.moveStepper((int)constrain(delta, -4000L, 4000L), delayUs);
  _server.send(ok ? 200 : 403, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleLegacyGreenhouseActuators() {
  sendCorsHeaders();
  StaticJsonDocument<512> doc;
  if (!parseLegacyJson(_server, doc)) return;
  bool fanOn = doc["fanOn"] | false;
  bool pumpOn = doc["pumpOn"] | false;
  g_dev2ActiveProject = 24;
  bool ok = !safetyManager.isEStopActive();
  if (ok) {
    actuatorManager.setRelay(RELAY_CH_EXHAUST_FAN, fanOn);
    actuatorManager.setRelay(RELAY_CH_GREENHOUSE_MIST, pumpOn);
  }
  _server.send(ok ? 200 : 403, F("application/json"), ok ? F("{\"success\":true}") : F("{\"success\":false}"));
}

void WebApiServer::handleNotFound() {
  sendCorsHeaders();
  _server.send(404, F("application/json"), F("{\"error\":\"Not Found\",\"deviceId\":\"" DEVICE_ID "\"}"));
}
