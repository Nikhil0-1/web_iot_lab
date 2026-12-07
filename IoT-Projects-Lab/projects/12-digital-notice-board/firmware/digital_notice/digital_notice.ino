/**
 * TECH IOT WARRIORS — PROJECT 12: DIGITAL NOTICE BOARD (Standalone + Smart OLED)
 * Supports ESP8266 NodeMCU & ESP32 DevKit with 0.96" SSD1306 128x64 OLED.
 */
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  #include <ESP8266mDNS.h>
  ESP8266WebServer server(80);
  #define PIN_OLED_SDA 4
  #define PIN_OLED_SCL 5
#elif defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  #include <ESPmDNS.h>
  WebServer server(80);
  #define PIN_OLED_SDA 21
  #define PIN_OLED_SCL 22
#endif

#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* AP_SSID   = "TechIoTW_Notice12";
const char* AP_PASS   = "tech123456";

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

String noticeMsg = "TECH IOT WARRIORS: P12 READY";
int scrollSpeed = 2;
int fontSize = 2;
String textAlign = "center";
int textX = 128;
int measuredWidth = 0;
bool isLongMsg = false;
bool oledReady = false;
bool dashboardActive = false;
unsigned long lastScrollMs = 0;
unsigned long lastIdleAnimMs = 0;
unsigned long lastHeartbeatMs = 0;
uint8_t idleDots = 0;
String activeIp = "192.168.4.1";

void addCors() {
  server.sendHeader(F("Access-Control-Allow-Origin"), F("*"));
  server.sendHeader(F("Access-Control-Allow-Methods"), F("GET, POST, OPTIONS"));
  server.sendHeader(F("Access-Control-Allow-Headers"), F("Content-Type, Accept, X-Requested-With"));
  server.sendHeader(F("Access-Control-Allow-Private-Network"), F("true"));
}

void recalcMetrics() {
  if (!oledReady) return;
  display.setTextSize(fontSize);
  display.setTextWrap(false);
  int16_t x1, y1; uint16_t w, h;
  display.getTextBounds(noticeMsg, 0, 0, &x1, &y1, &w, &h);
  measuredWidth = (int)w;
  isLongMsg = (measuredWidth > 120);
  if (!isLongMsg || scrollSpeed == 0) {
    if (textAlign == "left") textX = 2;
    else if (textAlign == "right") textX = max(2, SCREEN_WIDTH - measuredWidth - 2);
    else textX = max(2, (SCREEN_WIDTH - measuredWidth) / 2);
  } else {
    textX = 12;
  }
}

void drawOledFrame() {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);

  if (!dashboardActive) {
    display.fillRect(0, 0, 128, 13, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.setCursor(18, 3);
    display.print(F("TechIoTWarriors"));
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(10, 19);
    display.print(F("Device IP Address"));
    display.drawRoundRect(4, 30, 120, 15, 3, SSD1306_WHITE);
    display.setCursor(10, 34);
    display.print(activeIp);
    display.setCursor(2, 52);
    display.print(F("Waiting for Dashboard"));
    for (uint8_t i = 0; i < (idleDots % 4); i++) display.print('.');
    display.display();
    return;
  }

  display.setTextSize(fontSize);
  display.setTextColor(SSD1306_WHITE);
  if (scrollSpeed == 0 && isLongMsg) {
    display.setTextWrap(true);
    display.setCursor(2, 16);
    display.print(noticeMsg);
    display.setTextWrap(false);
  } else {
    int msgY = (fontSize == 1) ? 28 : (fontSize == 3 ? 18 : 23);
    display.setCursor(textX, msgY);
    display.print(noticeMsg);
  }

  display.fillRect(0, 0, 128, 12, SSD1306_BLACK);
  display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(2, 2);
  display.print(F("TechIoTWarriors"));
  display.setCursor(106, 2);
  display.print(F("P12"));

  display.fillRect(0, 52, 128, 12, SSD1306_BLACK);
  display.setTextColor(SSD1306_WHITE);
  display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  display.setCursor(2, 55);
  display.print(activeIp);
  display.setCursor(92, 55);
  if (scrollSpeed == 0) display.print(F("STATIC"));
  else { display.print(F("SPD:")); display.print(scrollSpeed); }
  display.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C) || display.begin(SSD1306_SWITCHCAPVCC, 0x3D);
  if (oledReady) {
    for (int pct = 20; pct <= 100; pct += 20) {
      display.clearDisplay();
      display.setTextWrap(false);
      display.drawRoundRect(2, 2, 124, 60, 4, SSD1306_WHITE);
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(1);
      display.setCursor(18, 12); display.print(F("TechIoTWarriors"));
      display.setCursor(14, 25); display.print(F("Notice Board P12"));
      display.drawRoundRect(16, 40, 96, 10, 2, SSD1306_WHITE);
      display.fillRect(18, 42, map(pct, 0, 100, 0, 92), 6, SSD1306_WHITE);
      display.display();
      delay(80);
    }
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) { delay(350); tries++; }
  if (WiFi.status() == WL_CONNECTED) activeIp = WiFi.localIP().toString();
  else { WiFi.mode(WIFI_AP); WiFi.softAP(AP_SSID, AP_PASS); activeIp = WiFi.softAPIP().toString(); }

  if (oledReady) {
    display.clearDisplay();
    display.setTextWrap(false);
    display.fillRect(0, 0, 128, 13, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(18, 3); display.print(F("TechIoTWarriors"));
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(25, 17); display.print(F("IoT Smart Lab"));
    display.drawRoundRect(4, 28, 120, 17, 3, SSD1306_WHITE);
    display.setCursor(10, 33); display.print(F("IP: ")); display.print(activeIp);
    display.setCursor(18, 52); display.print(F("Project 12 Ready"));
    display.display();
    delay(2500);
  }

  recalcMetrics();
  drawOledFrame();

  server.onNotFound([]() {
    if (server.method() == HTTP_OPTIONS) { addCors(); server.send(204); }
    else { addCors(); server.send(404, F("application/json"), F("{\"error\":\"Not found\"}")); }
  });
  server.on(F("/api/health"), HTTP_GET, []() {
    addCors();
    server.send(200, F("application/json"), "{\"status\":\"ok\",\"ip\":\"" + activeIp + "\"}");
  });
  server.on(F("/api/device"), HTTP_GET, []() {
    addCors();
    server.send(200, F("application/json"), "{\"deviceId\":\"techiot-p12\",\"ip\":\"" + activeIp + "\",\"supportedProjects\":[\"12-digital-notice-board\",\"12\"]}");
  });
  server.on(F("/api/project/select"), HTTP_POST, []() {
    addCors();
    dashboardActive = true;
    lastHeartbeatMs = millis();
    drawOledFrame();
    server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":12}"));
  });
  server.on(F("/api/project/disconnect"), HTTP_POST, []() {
    addCors();
    dashboardActive = false;
    drawOledFrame();
    server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":0}"));
  });
  auto sendNoticeJson = []() {
    addCors();
    dashboardActive = true;
    lastHeartbeatMs = millis();
    JsonDocument doc;
    doc["projectId"] = "12-digital-notice-board";
    doc["active_message"] = noticeMsg;
    doc["activeMessage"] = noticeMsg;
    doc["scroll_speed"] = scrollSpeed;
    doc["font_size"] = fontSize;
    doc["align"] = textAlign;
    doc["ip"] = activeIp;
    doc["status"] = "ready";
    String out; serializeJson(doc, out);
    server.send(200, F("application/json"), out);
  };
  server.on(F("/api/readings"), HTTP_GET, sendNoticeJson);
  server.on(F("/api/notice"), HTTP_GET, sendNoticeJson);
  auto handleNoticePost = []() {
    addCors();
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) {
      server.send(400, F("application/json"), F("{\"error\":\"Invalid JSON\"}"));
      return;
    }
    if (!doc["message"].isNull()) {
      noticeMsg = doc["message"].as<String>();
      noticeMsg.trim();
      if (noticeMsg.length() > 160) noticeMsg = noticeMsg.substring(0, 160);
    }
    if (!doc["speed"].isNull()) scrollSpeed = constrain(doc["speed"].as<int>(), 0, 6);
    if (!doc["fontSize"].isNull()) fontSize = constrain(doc["fontSize"].as<int>(), 1, 3);
    if (!doc["align"].isNull()) textAlign = doc["align"].as<String>();
    dashboardActive = true;
    lastHeartbeatMs = millis();
    recalcMetrics();
    drawOledFrame();
    server.send(200, F("application/json"), F("{\"success\":true}"));
  };
  server.on(F("/api/command"), HTTP_POST, handleNoticePost);
  server.on(F("/api/notice"), HTTP_POST, handleNoticePost);
  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();
  if (!dashboardActive && now - lastIdleAnimMs >= 450) {
    lastIdleAnimMs = now;
    idleDots++;
    drawOledFrame();
  }
  if (dashboardActive && now - lastHeartbeatMs > 15000) {
    dashboardActive = false;
    drawOledFrame();
  }
  if (oledReady && dashboardActive && isLongMsg && scrollSpeed > 0) {
    unsigned long interval = (scrollSpeed == 4) ? 25 : ((scrollSpeed == 1) ? 60 : 35);
    if (now - lastScrollMs >= interval) {
      lastScrollMs = now;
      textX -= scrollSpeed;
      if (textX < -(measuredWidth + 8)) textX = SCREEN_WIDTH;
      drawOledFrame();
    }
  }
}
