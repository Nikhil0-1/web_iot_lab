/**
 * =============================================================================
 * TECH IOT WARRIORS — DEVICE C: SMART SYSTEMS HUB (SMART OLED EDITION)
 * IoT Projects Lab (Projects 25 to 36)
 * =============================================================================
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include "config.h"
#include "pin_config.h"

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_I2C_ADDR_1 0x3C
#define OLED_I2C_ADDR_2 0x3D

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
ESP8266WebServer server(WEB_SERVER_PORT);

volatile unsigned long g_dev3FlowPulses = 0;
unsigned long lastFlowSampleMs = 0;
unsigned long lastFlowPulseSnap = 0;
float flowCalFactor = 7.5f;
float flowRateLpm = 0.0f;
float flowTotalLiters = 0.0f;
float flowFreqHz = 0.0f;

float batteryVolts = 12.42;
float energyKwh = 0.0;
float solarPowerW = 0.0;
bool pirMotion = false;
bool alarmArmed = true;
String noticeMessage = "TECH IOT WARRIORS: P35 READY";
int noticeScrollSpeed = 2;
int noticeFontSize = 2;
String noticeAlign = "center";
int noticeTextX = 12;
int noticeMeasuredWidth = 0;
bool noticeIsLong = false;
unsigned long lastOledScroll = 0;
unsigned long lastOledRedrawMs = 0;
uint8_t animFrame = 0;
bool oledReady = false;
String activeIp = "192.168.4.3";
bool isStation = false;

uint8_t activeProject = 0;
String activeClientId = "";
unsigned long lastHeartbeatMs = 0;

int visitorCount = 0;
int dustbinFillPct = 0;
bool dustbinLidOpen = false;
bool parkingBarrierOpen = false;
int parkingOccupiedSlots = 0;

void IRAM_ATTR onDev3FlowPulse() { g_dev3FlowPulses++; }

void addCors() {
  server.sendHeader(F("Access-Control-Allow-Origin"), F("*"));
  server.sendHeader(F("Access-Control-Allow-Methods"), F("GET, POST, OPTIONS"));
  server.sendHeader(F("Access-Control-Allow-Headers"), F("Content-Type, Accept, Authorization, X-Requested-With"));
  server.sendHeader(F("Access-Control-Allow-Private-Network"), F("true"));
}

void handleOptions() { addCors(); server.send(204); }

uint8_t parseDev3Proj(const String& idRaw) {
  String id = idRaw; id.trim(); id.toLowerCase();
  int n = id.toInt();
  if (n >= 25 && n <= 36) return (uint8_t)n;
  if (id.startsWith("25") || id.indexOf("parking") >= 0) return 25;
  if (id.startsWith("26") || id.indexOf("attendance") >= 0) return 26;
  if (id.startsWith("27") || id.indexOf("door-access") >= 0) return 27;
  if (id.startsWith("28") || id.indexOf("dustbin") >= 0) return 28;
  if (id.startsWith("29") || id.indexOf("flow") >= 0) return 29;
  if (id.startsWith("30") || id.indexOf("intrusion") >= 0) return 30;
  if (id.startsWith("31") || id.indexOf("visitor") >= 0) return 31;
  if (id.startsWith("32") || id.indexOf("energy") >= 0) return 32;
  if (id.startsWith("33") || id.indexOf("battery") >= 0) return 33;
  if (id.startsWith("34") || id.indexOf("solar") >= 0) return 34;
  if (id.startsWith("35") || id.indexOf("notice") >= 0) return 35;
  if (id.startsWith("36") || id.indexOf("occupancy") >= 0) return 36;
  return 0;
}

void recalculateNoticeMetrics() {
  if (!oledReady) return;
  display.setTextSize(noticeFontSize);
  display.setTextWrap(false);
  int16_t x1, y1; uint16_t w, h;
  display.getTextBounds(noticeMessage, 0, 0, &x1, &y1, &w, &h);
  noticeMeasuredWidth = (int)w;
  noticeIsLong = (noticeMeasuredWidth > 118);
  if (!noticeIsLong || noticeScrollSpeed == 0) {
    if (noticeAlign == "left") noticeTextX = 2;
    else if (noticeAlign == "right") noticeTextX = max(2, SCREEN_WIDTH - noticeMeasuredWidth - 2);
    else noticeTextX = max(2, (SCREEN_WIDTH - noticeMeasuredWidth) / 2);
  } else {
    noticeTextX = 12;
  }
}

void displayStartupIp(const String& ip, bool isSta, int holdMs) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextWrap(false);
  display.fillRect(0, 0, 128, 13, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(19, 3);
  display.print(F("TechIoTWarriors"));

  display.setTextColor(SSD1306_WHITE);
  display.setCursor(25, 17);
  display.print(F("IoT Smart Lab"));
  display.drawRoundRect(4, 28, 120, 17, 3, SSD1306_WHITE);
  display.setCursor(10, 33);
  display.print(F("IP: "));
  display.print(ip);
  display.setCursor(6, 52);
  display.print(isSta ? F("Wi-Fi: STA Ready") : F("Wi-Fi: AP Hotspot"));
  display.display();

  unsigned long start = millis();
  while (millis() - start < (unsigned long)holdMs) { delay(40); yield(); }
}

void drawHeader(const char* badge) {
  display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(3, 2);
  display.print(F("TechIoTWarriors"));
  display.setCursor(104, 2);
  display.print(badge);
  display.setTextColor(SSD1306_WHITE);
}

void drawFooter(const char* statusTag) {
  display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(2, 55);
  display.print(activeIp);
  display.setCursor(104, 55);
  display.print(statusTag);
}

void drawAnim(uint8_t proj, uint8_t f) {
  const int cx = 107; const int cy = 32;
  if (proj == 29) {
    display.drawRect(cx - 14, cy - 8, 28, 16, SSD1306_WHITE);
    int off = (f * 3) % 8;
    for (int x = cx - 12 + off; x < cx + 12; x += 8) {
      display.drawLine(x, cy - 3, min(cx + 12, x + 4), cy, SSD1306_WHITE);
      display.drawLine(x, cy + 3, min(cx + 12, x + 4), cy, SSD1306_WHITE);
    }
  } else if (proj == 33) {
    display.drawRect(cx - 10, 18, 20, 28, SSD1306_WHITE);
    display.fillRect(cx - 4, 15, 8, 3, SSD1306_WHITE);
    int bars = (f % 4) + 1;
    for (int b = 0; b < bars; b++) display.fillRect(cx - 7, 40 - b * 5, 14, 3, SSD1306_WHITE);
  } else if (proj == 32) {
    display.drawRect(89, 16, 36, 32, SSD1306_WHITE);
    for (int x = 91; x < 123; x++) display.drawPixel(x, cy + (int)(sin((x - 91 + f * 3) * 0.35f) * 10), SSD1306_WHITE);
  } else {
    display.drawRoundRect(cx - 12, 16, 24, 32, 3, SSD1306_WHITE);
    display.drawCircle(cx, cy, 3 + (f % 7), SSD1306_WHITE);
  }
}

void renderOled() {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextWrap(false);

  if (activeProject == 0) {
    drawHeader("LAB");
    display.setTextSize(1);
    display.setCursor(10, 16);
    display.print(F("Device IP Address"));
    display.drawRoundRect(4, 26, 120, 14, 2, SSD1306_WHITE);
    display.setCursor(10, 29);
    display.print(activeIp);
    display.setCursor(4, 44);
    display.print(F("Waiting for Dashboard"));
    for (uint8_t i = 0; i < (animFrame % 4); i++) display.print('.');
    drawFooter(isStation ? "STA" : "AP");
    display.display();
    return;
  }

  char badge[6];
  snprintf(badge, sizeof(badge), "P%02d", activeProject);

  if (activeProject == 35) {
    display.setTextSize(noticeFontSize);
    display.setTextColor(SSD1306_WHITE);
    int msgY = (noticeFontSize == 1) ? 28 : ((noticeFontSize == 3) ? 18 : 23);
    display.setCursor(noticeTextX, msgY);
    display.print(noticeMessage);
    display.fillRect(0, 0, 128, 12, SSD1306_BLACK);
    drawHeader(badge);
    display.fillRect(0, 52, 128, 12, SSD1306_BLACK);
    drawFooter("LIVE");
    display.display();
    return;
  }

  drawHeader(badge);
  const char* titles[12] = {
    "PARKING BAY", "RFID ATTEND", "DOOR ACCESS", "SMART BIN",
    "FLOW METER", "INTRUSION", "VISITOR CNT", "ENERGY METER",
    "BATTERY MON", "SOLAR PANEL", "NOTICE BOARD", "OCCUPANCY"
  };
  display.setTextSize(1);
  display.setCursor(2, 14);
  display.print(titles[activeProject - 25]);
  display.drawLine(2, 23, 84, 23, SSD1306_WHITE);

  char l1[16] = "", l2[16] = "";
  switch (activeProject) {
    case 25: snprintf(l1, sizeof(l1), "Slots: %d/4", parkingOccupiedSlots); snprintf(l2, sizeof(l2), "Gate : %s", parkingBarrierOpen ? "OPEN" : "SHUT"); break;
    case 26: snprintf(l1, sizeof(l1), "RFID Reader"); snprintf(l2, sizeof(l2), "Scan Tag..."); break;
    case 27: snprintf(l1, sizeof(l1), "Door Access"); snprintf(l2, sizeof(l2), "Lock Ready"); break;
    case 28: snprintf(l1, sizeof(l1), "Fill: %d%%", dustbinFillPct); snprintf(l2, sizeof(l2), "Lid : %s", dustbinLidOpen ? "OPEN" : "SHUT"); break;
    case 29: snprintf(l1, sizeof(l1), "Flow: %.2fL/m", flowRateLpm); snprintf(l2, sizeof(l2), "Tot : %.2f L", flowTotalLiters); break;
    case 30: snprintf(l1, sizeof(l1), alarmArmed ? "State: ARMED" : "State: DISARM"); snprintf(l2, sizeof(l2), pirMotion ? "ALERT: MOTION!" : "Zone : CLEAR"); break;
    case 31: snprintf(l1, sizeof(l1), "Count: %d", visitorCount); snprintf(l2, sizeof(l2), "Beam Ready"); break;
    case 32: snprintf(l1, sizeof(l1), "Energy:%.2f", energyKwh); snprintf(l2, sizeof(l2), "kWh Live"); break;
    case 33: snprintf(l1, sizeof(l1), "Volt: %.2fV", batteryVolts); snprintf(l2, sizeof(l2), "ADC Ready"); break;
    case 34: snprintf(l1, sizeof(l1), "Solar:%.1fW", solarPowerW); snprintf(l2, sizeof(l2), "INA219 I2C"); break;
    case 36: snprintf(l1, sizeof(l1), "Zone : %s", pirMotion ? "ACTIVE" : "VACANT"); snprintf(l2, sizeof(l2), "mmWave/PIR"); break;
    default: break;
  }

  display.setCursor(2, 27); display.print(l1);
  display.setCursor(2, 39); display.print(l2);
  drawAnim(activeProject, animFrame);
  drawFooter("LIVE");
  display.display();
}

void setup() {
  Serial.begin(115200);
  delay(150);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);

  if (display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR_1) || display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR_2)) {
    oledReady = true;
    for (int pct = 20; pct <= 100; pct += 20) {
      display.clearDisplay();
      display.setTextWrap(false);
      display.drawRoundRect(2, 2, 124, 60, 4, SSD1306_WHITE);
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(1);
      display.setCursor(19, 12); display.print(F("TechIoTWarriors"));
      display.setCursor(16, 25); display.print(F("Smart Systems P25-36"));
      display.drawRoundRect(16, 40, 96, 10, 2, SSD1306_WHITE);
      display.fillRect(18, 42, map(pct, 0, 100, 0, 92), 6, SSD1306_WHITE);
      display.display();
      delay(90);
    }
  }

  pinMode(PIN_PIR_MOTION, INPUT);
  pinMode(PIN_PIEZO_SIREN, OUTPUT);
  pinMode(PIN_STATUS_LED, OUTPUT);
  pinMode(PIN_FLOW_SENSOR, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_SENSOR), onDev3FlowPulse, RISING);
  digitalWrite(PIN_PIEZO_SIREN, LOW);

  WiFi.persistent(false);
  WiFi.disconnect(true);
  delay(100);
  WiFi.mode(WIFI_STA);
  WiFi.begin(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 22) { delay(350); attempts++; }

  if (WiFi.status() == WL_CONNECTED) {
    isStation = true;
    activeIp = WiFi.localIP().toString();
  } else {
    isStation = false;
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    activeIp = WiFi.softAPIP().toString();
  }

  MDNS.begin(MDNS_HOSTNAME);
  displayStartupIp(activeIp, isStation, 3500);
  recalculateNoticeMetrics();
  renderOled();

  server.onNotFound([]() {
    if (server.method() == HTTP_OPTIONS) handleOptions();
    else { addCors(); server.send(404, "application/json", "{\"error\":\"Endpoint not found\"}"); }
  });

  server.on(F("/api/health"), HTTP_OPTIONS, handleOptions);
  server.on(F("/api/health"), HTTP_GET, []() {
    addCors();
    server.send(200, "application/json", "{\"status\":\"ok\",\"activeProject\":" + String(activeProject) + ",\"ip\":\"" + activeIp + "\"}");
  });

  server.on(F("/api/device"), HTTP_OPTIONS, handleOptions);
  server.on(F("/api/device"), HTTP_GET, []() {
    addCors();
    JsonDocument doc;
    doc["deviceId"] = DEVICE_ID;
    doc["firmwareVersion"] = FIRMWARE_VERSION;
    doc["ip"] = activeIp;
    doc["activeProject"] = activeProject;
    JsonArray projs = doc["supportedProjects"].to<JsonArray>();
    const char* slugs[] = {
      "25-smart-parking-assistant", "26-rfid-attendance-system", "27-rfid-door-access",
      "28-smart-dustbin", "29-water-flow-meter", "30-intrusion-detection-alarm",
      "31-visitor-counter", "32-smart-energy-meter", "33-battery-voltage-monitor",
      "34-solar-panel-monitor", "35-digital-notice-board", "36-smart-room-occupancy"
    };
    for (int i = 0; i < 12; i++) projs.add(slugs[i]);
    String out; serializeJson(doc, out);
    server.send(200, "application/json", out);
  });

  server.on(F("/api/project/select"), HTTP_OPTIONS, handleOptions);
  server.on(F("/api/project/select"), HTTP_POST, []() {
    addCors();
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}"); return; }
    uint8_t n = doc["projectNumber"] | 0;
    if (n == 0 && !doc["projectId"].isNull()) n = parseDev3Proj(doc["projectId"].as<String>());
    if (n < 25 || n > 36) { server.send(400, "application/json", "{\"error\":\"Invalid project (25..36)\"}"); return; }
    activeProject = n;
    activeClientId = doc["clientId"] | "";
    lastHeartbeatMs = millis();
    if (activeProject == 35) recalculateNoticeMetrics();
    renderOled();
    server.send(200, "application/json", "{\"success\":true,\"activeProject\":" + String(activeProject) + "}");
  });

  server.on(F("/api/project/disconnect"), HTTP_OPTIONS, handleOptions);
  server.on(F("/api/project/disconnect"), HTTP_POST, []() {
    addCors();
    String reqCid = "";
    if (server.hasArg("plain")) { JsonDocument d; if (!deserializeJson(d, server.arg("plain"))) reqCid = d["clientId"] | ""; }
    if (activeClientId.length() == 0 || reqCid.length() == 0 || reqCid == activeClientId) {
      activeProject = 0;
      activeClientId = "";
      renderOled();
    }
    server.send(200, "application/json", "{\"success\":true,\"activeProject\":0}");
  });

  server.on(F("/api/readings"), HTTP_OPTIONS, handleOptions);
  server.on(F("/api/readings"), HTTP_GET, []() {
    addCors();
    uint8_t req = activeProject >= 25 ? activeProject : 33;
    if (server.hasArg("project")) { uint8_t p = parseDev3Proj(server.arg("project")); if (p) req = p; }
    else if (server.hasArg("p")) { uint8_t p = parseDev3Proj(server.arg("p")); if (p) req = p; }

    if (activeProject != 0 && activeProject != req) {
      server.send(200, "application/json", "{\"sessionConflict\":true,\"activeProject\":" + String(activeProject) + ",\"error\":\"OLED active on another project.\"}");
      return;
    }
    if (activeProject == 0) activeProject = req;
    lastHeartbeatMs = millis();

    int raw = analogRead(PIN_ADC_BATT);
    batteryVolts = (raw / 1023.0f) * ADC_REF_VOLTAGE * BATTERY_DIVIDER_RATIO;
    pirMotion = (digitalRead(PIN_PIR_MOTION) == HIGH);

    JsonDocument doc;
    doc["projectNumber"] = req;
    doc["sensorStatus"] = "ok";
    JsonObject r = doc["readings"].to<JsonObject>();
    r["flowRateLpm"] = flowRateLpm;
    r["totalLiters"] = flowTotalLiters;
    r["pulseCount"] = g_dev3FlowPulses;
    r["frequencyHz"] = flowFreqHz;
    r["calibrationFactor"] = flowCalFactor;
    doc["battery_volts"] = batteryVolts;
    doc["motion_detected"] = pirMotion;
    doc["armed"] = alarmArmed;
    doc["active_message"] = noticeMessage;
    doc["scroll_speed"] = noticeScrollSpeed;
    doc["font_size"] = noticeFontSize;
    doc["ip"] = activeIp;
    String out; serializeJson(doc, out);
    server.send(200, "application/json", out);
  });

  server.on(F("/api/command"), HTTP_OPTIONS, handleOptions);
  server.on(F("/api/command"), HTTP_POST, []() {
    addCors();
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "application/json", "{\"error\":\"Bad JSON\"}"); return; }
    lastHeartbeatMs = millis();
    if (!doc["message"].isNull()) {
      String msg = doc["message"].as<String>(); msg.trim();
      if (msg.length() > 160) msg = msg.substring(0, 160);
      if (msg.length() > 0) noticeMessage = msg;
      recalculateNoticeMetrics();
    }
    if (!doc["speed"].isNull()) noticeScrollSpeed = doc["speed"].as<int>();
    if (!doc["fontSize"].isNull()) { noticeFontSize = constrain(doc["fontSize"].as<int>(), 1, 3); recalculateNoticeMetrics(); }
    if (!doc["align"].isNull()) { noticeAlign = doc["align"].as<String>(); recalculateNoticeMetrics(); }
    if (!doc["flowCalFactor"].isNull()) flowCalFactor = constrain(doc["flowCalFactor"].as<float>(), 0.5f, 100.0f);
    if (String((const char*)(doc["command"] | "")) == "flow_reset") {
      noInterrupts(); g_dev3FlowPulses = 0; lastFlowPulseSnap = 0; interrupts();
      flowTotalLiters = 0.0f;
    }
    if (!doc["armed"].isNull()) alarmArmed = doc["armed"];
    if (!doc["barrierOpen"].isNull()) parkingBarrierOpen = doc["barrierOpen"];
    if (!doc["lidOpen"].isNull()) dustbinLidOpen = doc["lidOpen"];
    if (!doc["siren"].isNull()) digitalWrite(PIN_PIEZO_SIREN, doc["siren"].as<bool>() ? HIGH : LOW);
    renderOled();
    server.send(200, "application/json", "{\"success\":true,\"active_message\":\"" + noticeMessage + "\"}");
  });

  server.begin();
}

void loop() {
  MDNS.update();
  server.handleClient();
  unsigned long now = millis();

  if (now - lastFlowSampleMs >= 1000) {
    lastFlowSampleMs = now;
    noInterrupts(); unsigned long cur = g_dev3FlowPulses; interrupts();
    unsigned long delta = cur - lastFlowPulseSnap;
    lastFlowPulseSnap = cur;
    flowFreqHz = (float)delta;
    flowRateLpm = flowFreqHz / max(0.5f, flowCalFactor);
    flowTotalLiters += (flowRateLpm / 60.0f);
  }

  if (activeProject != 0 && (now - lastHeartbeatMs > 15000)) {
    activeProject = 0;
    activeClientId = "";
    renderOled();
  }

  if (!oledReady) return;
  if (activeProject == 35 && noticeIsLong && noticeScrollSpeed > 0) {
    unsigned long interval = (noticeScrollSpeed >= 4) ? 28 : ((noticeScrollSpeed == 1) ? 65 : 38);
    if (now - lastOledScroll >= interval) {
      lastOledScroll = now;
      noticeTextX -= noticeScrollSpeed;
      if (noticeTextX < -(noticeMeasuredWidth + 8)) noticeTextX = SCREEN_WIDTH;
      animFrame++;
      renderOled();
    }
  } else {
    unsigned long interval = (activeProject == 0) ? 350 : 140;
    if (now - lastOledRedrawMs >= interval) {
      lastOledRedrawMs = now;
      animFrame++;
      renderOled();
    }
  }
}
