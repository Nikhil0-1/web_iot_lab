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
unsigned long lastHeartbeatMs = 0;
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
    textX = SCREEN_WIDTH;
  }
}

void drawOledFrame() {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);

  if (!dashboardActive) {
    display.setCursor(18, 4);
    display.print(F("TechIoTWarriors"));
    display.drawLine(0, 15, 127, 15, SSD1306_WHITE);
    display.setCursor(10, 22);
    display.print(F("Device IP Address"));
    display.drawRoundRect(4, 33, 120, 15, 3, SSD1306_WHITE);
    display.setCursor(10, 37);
    display.print(activeIp);
    display.setCursor(2, 54);
    display.print(F("Waiting for Dashboard."));
    display.display();
    return;
  }

  display.setCursor(2, 1);
  display.print(F("TechIoTWarriors"));
  display.setCursor(106, 1);
  display.print(F("P12"));
  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  display.setTextSize(fontSize);
  int msgY = (fontSize == 1) ? 28 : (fontSize == 3 ? 20 : 24);
  display.setCursor(textX, msgY);
  display.print(noticeMsg);

  display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(2, 55);
  display.print(activeIp);
  display.setCursor(92, 55);
  display.print(scrollSpeed == 0 ? F("STATIC") : (String("SPD:") + String(scrollSpeed)));
  display.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C) || display.begin(SSD1306_SWITCHCAPVCC, 0x3D);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) { delay(350); tries++; }
  if (WiFi.status() == WL_CONNECTED) activeIp = WiFi.localIP().toString();
  else { WiFi.mode(WIFI_AP); WiFi.softAP(AP_SSID, AP_PASS); activeIp = WiFi.softAPIP().toString(); }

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
  server.on(F("/api/readings"), HTTP_GET, []() {
    addCors();
    dashboardActive = true;
    lastHeartbeatMs = millis();
    server.send(200, F("application/json"), "{\"projectId\":\"12-digital-notice-board\",\"active_message\":\"" + noticeMsg + "\",\"scroll_speed\":" + String(scrollSpeed) + ",\"font_size\":" + String(fontSize) + ",\"ip\":\"" + activeIp + "\"}");
  });
  server.on(F("/api/command"), HTTP_POST, []() {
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
    if (!doc["speed"].isNull()) scrollSpeed = doc["speed"].as<int>();
    if (!doc["fontSize"].isNull()) fontSize = constrain(doc["fontSize"].as<int>(), 1, 3);
    if (!doc["align"].isNull()) textAlign = doc["align"].as<String>();
    dashboardActive = true;
    lastHeartbeatMs = millis();
    recalcMetrics();
    drawOledFrame();
    server.send(200, F("application/json"), F("{\"success\":true}"));
  });
  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();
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
