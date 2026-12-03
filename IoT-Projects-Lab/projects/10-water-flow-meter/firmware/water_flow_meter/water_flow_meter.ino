/**
 * TECH IOT WARRIORS — PROJECT 10: WATER FLOW METER (Standalone + Smart OLED)
 * Real Hall-effect interrupt pulse metering + SSD1306 128x64 OLED.
 * Supports ESP8266 NodeMCU & ESP32 DevKit.
 */
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  ESP8266WebServer server(80);
  #define PIN_FLOW_PULSE 14 // D5 (GPIO14) — avoids I2C OLED D1/D2
  #define PIN_OLED_SDA 4    // D2 (GPIO4)
  #define PIN_OLED_SCL 5    // D1 (GPIO5)
#elif defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  WebServer server(80);
  #define PIN_FLOW_PULSE 27
  #define PIN_OLED_SDA 21
  #define PIN_OLED_SCL 22
#endif

#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* AP_SSID   = "TechIoTW_Flow10";
const char* AP_PASS   = "tech123456";

Adafruit_SSD1306 display(128, 64, &Wire, -1);
volatile unsigned long g_flowPulses = 0;
unsigned long lastSampleMs = 0;
unsigned long lastPulseSnap = 0;
float flowCalFactor = 7.5f;
float flowRateLpm = 0.0f;
float totalLiters = 0.0f;
float freqHz = 0.0f;
bool oledReady = false;
bool dashboardActive = false;
unsigned long lastHeartbeatMs = 0;
uint8_t animStep = 0;
String activeIp = "192.168.4.1";

void IRAM_ATTR onFlowPulse() { g_flowPulses++; }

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
  display.print(F("P10"));
  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  for (int x = (animStep % 12) - 12; x < 126; x += 12) {
    if (x >= 0 && x < 120) display.drawLine(x, 16, x + 5, 16, SSD1306_WHITE);
  }
  display.setCursor(2, 22);
  display.print(F("Flow : "));
  display.print(flowRateLpm, 2);
  display.print(F(" L/m"));
  display.setCursor(2, 33);
  display.print(F("Total: "));
  display.print(totalLiters, 2);
  display.print(F(" L"));
  display.setCursor(2, 43);
  display.print(F("K-Cal: "));
  display.print(flowCalFactor, 1);

  display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  display.setCursor(2, 55);
  display.print(activeIp);
  display.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C) || display.begin(SSD1306_SWITCHCAPVCC, 0x3D);
  pinMode(PIN_FLOW_PULSE, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_PULSE), onFlowPulse, RISING);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) { delay(350); tries++; }
  if (WiFi.status() == WL_CONNECTED) activeIp = WiFi.localIP().toString();
  else { WiFi.mode(WIFI_AP); WiFi.softAP(AP_SSID, AP_PASS); activeIp = WiFi.softAPIP().toString(); }
  drawOled();

  server.onNotFound([]() {
    if (server.method() == HTTP_OPTIONS) { addCors(); server.send(204); }
    else { addCors(); server.send(404, F("application/json"), F("{\"error\":\"Not found\"}")); }
  });
  server.on(F("/api/health"), HTTP_GET, []() { addCors(); server.send(200, F("application/json"), "{\"status\":\"ok\",\"ip\":\"" + activeIp + "\"}"); });
  server.on(F("/api/device"), HTTP_GET, []() { addCors(); server.send(200, F("application/json"), "{\"deviceId\":\"techiot-p10\",\"ip\":\"" + activeIp + "\",\"supportedProjects\":[\"10-water-flow-meter\",\"10\",\"water-flow-meter\"]}"); });
  server.on(F("/api/project/select"), HTTP_POST, []() { addCors(); dashboardActive = true; lastHeartbeatMs = millis(); drawOled(); server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":10}")); });
  server.on(F("/api/project/disconnect"), HTTP_POST, []() { addCors(); dashboardActive = false; drawOled(); server.send(200, F("application/json"), F("{\"success\":true,\"activeProject\":0}")); });
  server.on(F("/api/readings"), HTTP_GET, []() {
    addCors(); dashboardActive = true; lastHeartbeatMs = millis();
    JsonDocument doc;
    doc["projectId"] = "10-water-flow-meter";
    doc["sensorStatus"] = "ok";
    JsonObject r = doc["readings"].to<JsonObject>();
    r["flowRateLpm"] = flowRateLpm;
    r["totalLiters"] = totalLiters;
    r["pulseCount"] = g_flowPulses;
    r["frequencyHz"] = freqHz;
    r["calibrationFactor"] = flowCalFactor;
    String out; serializeJson(doc, out);
    server.send(200, F("application/json"), out);
  });
  server.on(F("/api/command"), HTTP_POST, []() {
    addCors();
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, F("application/json"), F("{\"error\":\"Invalid JSON\"}")); return; }
    if (!doc["flowCalFactor"].isNull()) flowCalFactor = constrain(doc["flowCalFactor"].as<float>(), 0.5f, 100.0f);
    if (String((const char*)(doc["command"] | "")) == "flow_reset") {
      noInterrupts(); g_flowPulses = 0; lastPulseSnap = 0; interrupts();
      totalLiters = 0.0f;
    }
    server.send(200, F("application/json"), F("{\"success\":true}"));
  });
  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();
  if (now - lastSampleMs >= 1000) {
    lastSampleMs = now;
    noInterrupts(); unsigned long cur = g_flowPulses; interrupts();
    unsigned long delta = cur - lastPulseSnap;
    lastPulseSnap = cur;
    freqHz = (float)delta;
    flowRateLpm = freqHz / max(0.5f, flowCalFactor);
    totalLiters += flowRateLpm / 60.0f;
    if (flowRateLpm > 0.05f) animStep += 3;
    drawOled();
  }
  if (dashboardActive && now - lastHeartbeatMs > 15000) { dashboardActive = false; drawOled(); }
}
