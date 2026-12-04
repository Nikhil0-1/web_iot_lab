/**
 * =============================================================================
 * TECH IOT WARRIORS — DEVICE 2: AUTOMATION & CONTROL HUB (SMART OLED EDITION)
 * IoT Projects Lab (Projects 13 to 24)
 *
 * Integrated 0.96" SSD1306 I2C OLED (128x64, D1 SCL / D2 SDA):
 *   - Boot animation -> Startup IP Splash -> Idle ("Waiting for Dashboard...")
 *   - Exclusive single-project live view + animation for P13..P24
 *   - Automatic return to Waiting + IP screen on disconnect or 15s timeout
 * =============================================================================
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include "config.h"
#include "pin_config.h"
#include "safety_manager.h"
#include "actuator_manager.h"
#include "telemetry.h"
#include "wifi_manager.h"
#include "web_api.h"

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDR_1 0x3C
#define OLED_ADDR_2 0x3D

static Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
static bool oledReady = false;
static unsigned long lastOledRedrawMs = 0;
static uint8_t oledAnimFrame = 0;

uint8_t g_dev2ActiveProject = 0;
String g_dev2ActiveClientId = "";
unsigned long g_dev2LastHeartbeatMs = 0;

void initOledDisplay() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);

  if (display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR_1) || display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR_2)) {
    oledReady = true;
    for (int pct = 20; pct <= 100; pct += 20) {
      display.clearDisplay();
      display.setTextWrap(false);
      display.drawRoundRect(2, 2, 124, 60, 4, SSD1306_WHITE);
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(1);
      display.setCursor(19, 12);
      display.print(F("TechIoTWarriors"));
      display.setCursor(18, 25);
      display.print(F("Automation P13-24"));
      display.drawRoundRect(16, 40, 96, 10, 2, SSD1306_WHITE);
      display.fillRect(18, 42, map(pct, 0, 100, 0, 92), 6, SSD1306_WHITE);
      display.display();
      delay(90);
    }
  } else {
    Serial.println(F("[OLED] SSD1306 0.96\" OLED not detected on 0x3C/0x3D."));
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
  while (millis() - start < (unsigned long)holdMs) {
    delay(40);
    yield();
  }
}

static void drawDev2Header(const char* badge) {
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

static void drawDev2Footer(const char* statusTag) {
  display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(2, 55);
  display.print(wifiManager.getIpAddress());
  display.setCursor(104, 55);
  display.print(statusTag);
}

static void drawDev2Anim(uint8_t proj, uint8_t f) {
  const int cx = 107;
  const int cy = 32;
  if (proj == 16 || proj == 23) {
    for (int r = 0; r < 2; r++) {
      for (int c = 0; c < 4; c++) {
        int idx = r * 4 + c;
        int rx = 91 + c * 9;
        int ry = 22 + r * 11;
        if (actuatorManager.state.relayState[idx]) display.fillRect(rx, ry, 7, 8, SSD1306_WHITE);
        else display.drawRect(rx, ry, 7, 8, SSD1306_WHITE);
      }
    }
  } else if (proj == 17 || proj == 18 || proj == 20 || proj == 21 || proj == 22) {
    display.drawCircle(cx, cy, 14, SSD1306_WHITE);
    float base = (proj == 20) ? (actuatorManager.state.servoAngleDeg * 0.017453f) : ((f * 30) * 0.017453f);
    int blades = (proj == 20) ? 1 : 3;
    for (int b = 0; b < blades; b++) {
      float a = base + b * 2.094f;
      display.drawLine(cx, cy, cx + cos(a) * 12, cy + sin(a) * 12, SSD1306_WHITE);
    }
    display.fillCircle(cx, cy, 2, SSD1306_WHITE);
  } else if (proj == 15) {
    display.fillCircle(cx, cy, 5, SSD1306_WHITE);
    for (int a = 0; a < 8; a++) {
      float rad = (a * 45 + (f % 2) * 22) * 0.017453f;
      display.drawLine(cx + cos(rad) * 8, cy + sin(rad) * 8, cx + cos(rad) * 13, cy + sin(rad) * 13, SSD1306_WHITE);
    }
  } else {
    display.drawRoundRect(cx - 12, 16, 24, 32, 3, SSD1306_WHITE);
    display.drawCircle(cx, cy, 3 + (f % 7), SSD1306_WHITE);
  }
}

void updateOledTelemetry() {
  if (!oledReady) return;
  unsigned long now = millis();

  if (g_dev2ActiveProject != 0 && (now - g_dev2LastHeartbeatMs > 15000)) {
    g_dev2ActiveProject = 0;
    g_dev2ActiveClientId = "";
  }

  unsigned long interval = (g_dev2ActiveProject == 0) ? 350 : 120;
  if (now - lastOledRedrawMs < interval) return;
  lastOledRedrawMs = now;
  oledAnimFrame++;

  display.clearDisplay();
  display.setTextWrap(false);

  if (g_dev2ActiveProject == 0) {
    drawDev2Header("LAB");
    display.setTextSize(1);
    display.setCursor(10, 16);
    display.print(F("Device IP Address"));
    display.drawRoundRect(4, 26, 120, 14, 2, SSD1306_WHITE);
    display.setCursor(10, 29);
    display.print(wifiManager.getIpAddress());
    display.setCursor(4, 44);
    display.print(F("Waiting for Dashboard"));
    for (uint8_t i = 0; i < (oledAnimFrame % 4); i++) display.print('.');
    drawDev2Footer(wifiManager.isApMode() ? "AP" : "STA");
    display.display();
    return;
  }

  char badge[6];
  snprintf(badge, sizeof(badge), "P%02d", g_dev2ActiveProject);
  drawDev2Header(badge);

  const char* titles[12] = {
    "PLANT WATER", "TANK CONTROL", "STREET LIGHT", "HOME RELAYS",
    "FAN SPEED", "EXHAUST FAN", "AUTO DOOR", "SERVO ANGLE",
    "DC MOTOR", "STEPPER", "8CH RELAY", "GREENHOUSE"
  };
  display.setTextSize(1);
  display.setCursor(2, 14);
  display.print(titles[g_dev2ActiveProject - 13]);
  display.drawLine(2, 23, 84, 23, SSD1306_WHITE);

  const ActuatorState& s = actuatorManager.state;
  char l1[16] = "", l2[16] = "";
  switch (g_dev2ActiveProject) {
    case 13: snprintf(l1, sizeof(l1), "Raw : %d", s.localAnalogRaw); snprintf(l2, sizeof(l2), "Pump: %s", s.relayState[RELAY_CH_PLANT_PUMP] ? "ON" : "OFF"); break;
    case 14: snprintf(l1, sizeof(l1), "Mode: AUTO"); snprintf(l2, sizeof(l2), "Pump: %s", s.relayState[RELAY_CH_TANK_PUMP] ? "ON" : "OFF"); break;
    case 15: snprintf(l1, sizeof(l1), "PWM : %d", s.streetLightPwm); snprintf(l2, sizeof(l2), s.streetLightAutoMode ? "Mode: AUTO" : "Mode: MAN"); break;
    case 16: snprintf(l1, sizeof(l1), "R1:%s R2:%s", s.relayState[2]?"ON":"0", s.relayState[3]?"ON":"0"); snprintf(l2, sizeof(l2), "R3:%s R4:%s", s.relayState[4]?"ON":"0", s.relayState[5]?"ON":"0"); break;
    case 17: snprintf(l1, sizeof(l1), "Duty: %d", s.fanPwmDuty); snprintf(l2, sizeof(l2), "RPM : %.0f", s.fanRpmEstimate); break;
    case 18: snprintf(l1, sizeof(l1), "Fan : %s", s.relayState[RELAY_CH_EXHAUST_FAN] ? "ON" : "OFF"); snprintf(l2, sizeof(l2), "Stop: %s", safetyManager.isEStopActive() ? "YES" : "NO"); break;
    case 19: snprintf(l1, sizeof(l1), "Door: %s", s.doorOpenState ? "OPEN" : "SHUT"); snprintf(l2, sizeof(l2), "Prox: %s", s.proximityTriggered ? "NEAR" : "CLR"); break;
    case 20: snprintf(l1, sizeof(l1), "Ang : %d deg", s.servoAngleDeg); snprintf(l2, sizeof(l2), "PWM : ACTIVE"); break;
    case 21: snprintf(l1, sizeof(l1), "Spd : %d", s.dcMotorSpeed); snprintf(l2, sizeof(l2), "Dir : %s", s.dcMotorDirection > 0 ? "FWD" : (s.dcMotorDirection < 0 ? "REV" : "STOP")); break;
    case 22: snprintf(l1, sizeof(l1), "Pos : %ld", s.stepperCurrentPos); snprintf(l2, sizeof(l2), "Tgt : %ld", s.stepperTargetPos); break;
    case 23: snprintf(l1, sizeof(l1), "1-4:%d%d%d%d", s.relayState[0], s.relayState[1], s.relayState[2], s.relayState[3]); snprintf(l2, sizeof(l2), "5-8:%d%d%d%d", s.relayState[4], s.relayState[5], s.relayState[6], s.relayState[7]); break;
    case 24: snprintf(l1, sizeof(l1), "Fan : %s", s.relayState[RELAY_CH_EXHAUST_FAN] ? "ON" : "OFF"); snprintf(l2, sizeof(l2), "Mist: %s", s.relayState[RELAY_CH_GREENHOUSE_MIST] ? "ON" : "OFF"); break;
    default: break;
  }

  display.setCursor(2, 27); display.print(l1);
  display.setCursor(2, 39); display.print(l2);
  drawDev2Anim(g_dev2ActiveProject, oledAnimFrame);
  drawDev2Footer(safetyManager.isEStopActive() ? "STOP" : "LIVE");
  display.display();
}

void setup() {
  Serial.begin(SERIAL_BAUD_RATE);
  delay(150);
  initOledDisplay();
  safetyManager.begin();
  actuatorManager.begin();
  wifiManager.begin();
  displayStartupIp(wifiManager.getIpAddress(), !wifiManager.isApMode(), 3500);
  webApiServer.begin();
  Serial.println(F("[SYSTEM] Device 2 Smart OLED Hub ready."));
}

void loop() {
  wifiManager.update();
  safetyManager.update();
  actuatorManager.update();
  webApiServer.update();
  updateOledTelemetry();
}
