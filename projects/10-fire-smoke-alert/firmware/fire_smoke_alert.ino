/**
 * TECH IOT WARRIORS — PROJECT 10: FIRE & SMOKE ALERT (Standalone + Smart OLED)
 * Supports ESP8266 NodeMCU & ESP32 DevKit with 0.96" SSD1306 128x64 OLED.
 */
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  ESP8266WebServer server(80);
  #define PIN_MQ2_AO     A0
  #define PIN_FLAME_DO   12 // D6 (GPIO12, INPUT_PULLUP, active LOW)
  #define PIN_BUZZER     14 // D5 (GPIO14)
  #define PIN_OLED_SDA   4  // D2
  #define PIN_OLED_SCL   5  // D1
#elif defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  WebServer server(80);
  #define PIN_MQ2_AO     34
  #define PIN_FLAME_DO   32
  #define PIN_BUZZER     15
  #define PIN_OLED_SDA   21
  #define PIN_OLED_SCL   22
#endif

#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* AP_SSID   = "TechIoTW_Fire10";
const char* AP_PASS   = "tech123456";

Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledReady = false;
bool dashboardActive = false;
unsigned long lastSampleMs = 0;
unsigned long lastHeartbeatMs = 0;
uint8_t animFrame = 0;

int smokePpm = 0;
int smokeThreshold = 300;
bool flameDetected = false;
bool alarmActive = false;
String activeIp = "192.168.4.1";

void addCors() {
  server.sendHeader(F("Access-Control-Allow-Origin"), F("*"));
  server.sendHeader(F("Access-Control-Allow-Methods"), F("GET, POST, OPTIONS"));
  server.sendHeader(F("Access-Control-Allow-Headers"), F("Content-Type, Accept, X-Requested-With"));
  server.sendHeader(F("Access-Control-Allow-Private-Network"), F("true"));
}

void drawOled() {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);

  if (!dashboardActive) {
    display.fillRect(0, 0, 128, 12, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.setCursor(18, 2);
    display.print(F("TechIoTWarriors"));
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(10, 17);
    display.print(F("Device IP Address"));
    display.drawRoundRect(4, 28, 120, 15, 3, SSD1306_WHITE);
    display.setCursor(10, 32);
    display.print(activeIp);
    display.setCursor(2, 50);
    display.print(F("Waiting for Dashboard"));
    for (uint8_t i = 0; i < (animFrame % 4); i++) display.print('.');
    display.display();
    return;
  }

  display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  display.setCursor(3, 2);
  display.print(F("TechIoTWarriors"));
  display.setCursor(106, 2);
  display.print(F("P10"));

  display.setTextColor(SSD1306_WHITE);
  display.setCursor(2, 14);
  display.print(F("FIRE & SMOKE"));
  display.drawLine(2, 23, 84, 23, SSD1306_WHITE);

  display.setCursor(2, 27);
  display.print(F("Smoke: "));
  display.print(smokePpm);
  display.print(F(" ppm"));

  display.setCursor(2, 38);
  display.print(F("Flame: "));
  display.print(flameDetected ? F("FIRE!") : (alarmActive ? F("WARN!") : F("SAFE")));

  // Animated flame / smoke icon on right region (X: 88..126)
  display.drawRect(88, 13, 38, 36, SSD1306_WHITE);
  int cx = 107;
  int flicker = (animFrame % 4) - 2;
  if (flameDetected || alarmActive) {
    display.fillTriangle(cx + flicker, 17, cx - 9, 44, cx + 9, 44, SSD1306_WHITE);
    display.fillTriangle(cx - flicker, 26, cx - 4, 44, cx + 4, 44, SSD1306_BLACK);
  } else {
    display.drawTriangle(cx, 20, cx - 7, 43, cx + 7, 43, SSD1306_WHITE);
    display.drawCircle(cx + (animFrame % 3) - 1, 17, 2, SSD1306_WHITE);
  }

  display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  display.setCursor(2, 55);
  display.print(activeIp);
  display.setCursor(102, 55);
  display.print(F("LIVE"));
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
      display.setCursor(14, 25); display.print(F("Fire & Smoke P10"));
      display.drawRoundRect(16, 40, 96, 10, 2, SSD1306_WHITE);
      display.fillRect(18, 42, map(pct, 0, 100, 0, 92), 6, SSD1306_WHITE);
      display.display();
      delay(80);
    }
  }
  pinMode(PIN_FLAME_DO, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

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
    display.setCursor(18, 52); display.print(F("Project 10 Ready"));
    display.display();
    delay(2500);
  }
  drawOled();

  server.onNotFound([]() {
    if (server.method() == HTTP_OPTIONS) { addCors(); server.send(204); }
    else { addCors(); server.send(404, F("application/json"), F("{\"error\":\"Not found\"}")); }
  });
  server.on(F("/api/health"), HTTP_GET, []() { addCors(); server.send(200, F("application/json"), "{\"status\":\"ok\",\"ip\":\"" + activeIp + "\"}"); });
  server.on(F("/api/device"), HTTP_GET, []() { addCors(); server.send(200, F("application/json"), "{\"deviceId\":\"techiot-p10\",\"ip\":\"" + activeIp + "\",\"supportedProjects\":[\"10-fire-smoke-alert\",\"10\",\"fire-smoke-alert\"]}"); });
  server.on(F("/api/project/select"), HTTP_POST, []() { addCors(); dashboardActive = true; lastHeartbeatMs = millis(); drawOled(); server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":10}")); });
  server.on(F("/api/project/disconnect"), HTTP_POST, []() { addCors(); dashboardActive = false; drawOled(); server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":0}")); });
  auto sendReadings = []() {
    addCors(); dashboardActive = true; lastHeartbeatMs = millis();
    JsonDocument doc;
    doc["projectId"] = "10-fire-smoke-alert";
    doc["sensorStatus"] = "ok";
    JsonObject r = doc["readings"].to<JsonObject>();
    r["smokePpm"] = smokePpm;
    r["smoke_ppm"] = smokePpm;
    r["flameDetected"] = flameDetected;
    r["flame_detected"] = flameDetected;
    r["alarmActive"] = alarmActive;
    r["smokeThreshold"] = smokeThreshold;
    String out; serializeJson(doc, out);
    server.send(200, F("application/json"), out);
  };
  server.on(F("/api/readings"), HTTP_GET, sendReadings);
  server.on(F("/api/fire"), HTTP_GET, sendReadings);
  server.on(F("/api/command"), HTTP_POST, []() {
    addCors();
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, F("application/json"), F("{\"error\":\"Invalid JSON\"}")); return; }
    if (!doc["smokeThreshold"].isNull()) smokeThreshold = constrain(doc["smokeThreshold"].as<int>(), 100, 1000);
    alarmActive = flameDetected || (smokePpm >= smokeThreshold);
    dashboardActive = true;
    lastHeartbeatMs = millis();
    drawOled();
    server.send(200, F("application/json"), "{\"success\":true,\"smokeThreshold\":" + String(smokeThreshold) + "}");
  });
  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();
  if (now - lastSampleMs >= 250) {
    lastSampleMs = now;
    int raw = analogRead(PIN_MQ2_AO);
    int maxAdc = 1023;
#if defined(ESP32)
    maxAdc = 4095;
#endif
    smokePpm = (raw <= 5) ? 0 : constrain(map(raw, 5, maxAdc, 15, 1200), 0, 2000);
    flameDetected = (digitalRead(PIN_FLAME_DO) == LOW);
    alarmActive = flameDetected || (smokePpm >= smokeThreshold);
    digitalWrite(PIN_BUZZER, alarmActive ? HIGH : LOW);
    animFrame++;
    drawOled();
  }
  if (dashboardActive && now - lastHeartbeatMs > 15000) {
    dashboardActive = false;
    drawOled();
  }
}
