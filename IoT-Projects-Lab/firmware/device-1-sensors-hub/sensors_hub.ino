/**
 * =============================================================================
 * TECH IOT WARRIORS — DEVICE 1: SENSORS & MONITORING HUB (SMART OLED EDITION)
 * IoT Projects Lab (Projects 01 to 12)
 *
 * Integrated 0.96" SSD1306 I2C OLED (128x64, D1 SCL / D2 SDA):
 *   - Boot animation -> Startup IP Splash -> Idle ("Waiting for Dashboard...")
 *   - Exclusive single-project live telemetry + animation upon dashboard IP connect
 *   - Clean automatic return to Waiting + IP screen on disconnect or timeout
 * =============================================================================
 */

#include <Arduino.h>
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ESP32)
  #include <WiFi.h>
#endif
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include "config.h"
#include "pin_config.h"
#include "calibration.h"
#include "telemetry.h"
#include "sensor_manager.h"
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
static unsigned long lastMarqueeMs = 0;
static uint8_t oledAnimFrame = 0;
static uint8_t prevRenderedProj = 255;

// Shared Smart OLED Session & Notice State (used by web_api.cpp)
uint8_t g_dev1ActiveProject = 0;
String g_dev1ActiveClientId = "";
unsigned long g_dev1LastHeartbeatMs = 0;
String g_dev1NoticeMsg = "TECH IOT WARRIORS: P12 READY";
int g_dev1NoticeSpeed = 2;
int g_dev1NoticeFont = 2;
String g_dev1NoticeAlign = "center";
bool g_dev1NoticeDirty = true;
int g_dev1SmokeThreshold = 300;
bool g_dev1BuzzerActive = false;
bool g_dev1BuzzerMuted = false;
static unsigned long g_buzzerChirpUntilMs = 0;

void triggerDev1BuzzerChirp(uint16_t durationMs) {
  if (!g_dev1BuzzerMuted) {
    g_buzzerChirpUntilMs = millis() + durationMs;
  }
}

static void updateActiveProjectBuzzer() {
  unsigned long now = millis();
  if (g_dev1BuzzerMuted) {
    digitalWrite(PIN_BUZZER, LOW);
    g_dev1BuzzerActive = false;
    return;
  }

  // Short confirmation chirp on connect/project-switch or notice update
  if (now < g_buzzerChirpUntilMs) {
    digitalWrite(PIN_BUZZER, HIGH);
    g_dev1BuzzerActive = true;
    return;
  }

  // When NO project is connected (Idle / Waiting for Dashboard), buzzer MUST stay OFF
  if (g_dev1ActiveProject == 0) {
    digitalWrite(PIN_BUZZER, LOW);
    g_dev1BuzzerActive = false;
    return;
  }

  // Active-Project Exclusive Buzzer Logic (only active project triggers buzzer; others rest)
  const Device1Telemetry& d = telemetryManager.data;
  bool shouldBuzz = false;
  uint16_t onMs = 150;
  uint16_t periodMs = 1000;

  switch (g_dev1ActiveProject) {
    case 1: // Radar proximity <= 30cm
      if (d.healthP01 == HEALTH_OK && d.radarDistanceCm > 0 && d.radarDistanceCm <= 30.0f) {
        shouldBuzz = true;
        onMs = 70;
        periodMs = (d.radarDistanceCm <= 12.0f) ? 200 : 500;
      }
      break;
    case 2: // RainWatch
      if (d.rainDetected || d.rainIntensityPct >= 25.0f) {
        shouldBuzz = true; onMs = 120; periodMs = 1400;
      }
      break;
    case 3: // TerraIQ Soil critical dry
      if (d.healthP03 == HEALTH_OK && d.soilMoisturePct < 20.0f) {
        shouldBuzz = true; onMs = 120; periodMs = 1800;
      }
      break;
    case 4: // ATMOS AI extreme heat
      if (d.healthP04 == HEALTH_OK && (d.dhtTempC >= 38.0f || d.dhtHeatIndexC >= 40.0f)) {
        shouldBuzz = true; onMs = 150; periodMs = 1200;
      }
      break;
    case 5: // Smart Air Quality hazardous AQI
      if (d.healthP05 == HEALTH_OK && d.mq135Aqi >= 150) {
        shouldBuzz = true; onMs = 220; periodMs = (d.mq135Aqi >= 250) ? 450 : 900;
      }
      break;
    case 6: // Gas Leakage
      if (d.healthP06 == HEALTH_OK && d.mq2AlarmActive) {
        shouldBuzz = true; onMs = 180; periodMs = 360;
      }
      break;
    case 7: // LDR extreme darkness
      if (d.ldrPercent < 10.0f) {
        shouldBuzz = true; onMs = 70; periodMs = 2500;
      }
      break;
    case 8: // DS18B20 Thermometer high thermal alert
      if (d.healthP08 == HEALTH_OK && (d.oneWireTempC >= 45.0f || d.oneWireTempC <= 2.0f)) {
        shouldBuzz = true; onMs = 180; periodMs = 800;
      }
      break;
    case 9: // Water Level overflow or critical empty
      if (d.healthP09 == HEALTH_OK && (d.waterLevelPct >= 92.0f || d.waterLevelPct <= 10.0f)) {
        shouldBuzz = true; onMs = 200; periodMs = 600;
      }
      break;
    case 10: // Fire & Smoke rapid siren
      if (d.flameDetected || d.smokeAlarmActive) {
        shouldBuzz = true; onMs = 120; periodMs = 240;
      }
      break;
    case 11: // TDS unsafe drinking water
      if (d.healthP11 == HEALTH_OK && d.tdsPpm >= 500.0f) {
        shouldBuzz = true; onMs = 180; periodMs = 1000;
      }
      break;
    case 12: // Digital Notice Board: chirp only on connect or new notice
    default:
      shouldBuzz = false;
      break;
  }

  if (shouldBuzz && (now % periodMs) < onMs) {
    digitalWrite(PIN_BUZZER, HIGH);
    g_dev1BuzzerActive = true;
  } else {
    digitalWrite(PIN_BUZZER, LOW);
    g_dev1BuzzerActive = false;
  }
}

static int dev1NoticeX = 12;
static int dev1NoticeW = 0;
static bool dev1NoticeIsLong = false;

static void recalcDev1Notice() {
  if (!oledReady) return;
  display.setTextSize(g_dev1NoticeFont);
  display.setTextWrap(false);
  int16_t x1, y1; uint16_t w, h;
  display.getTextBounds(g_dev1NoticeMsg, 0, 0, &x1, &y1, &w, &h);
  dev1NoticeW = (int)w;
  dev1NoticeIsLong = (dev1NoticeW > 120);
  if (!dev1NoticeIsLong || g_dev1NoticeSpeed == 0) {
    if (g_dev1NoticeAlign == "left") dev1NoticeX = 2;
    else if (g_dev1NoticeAlign == "right") dev1NoticeX = max(2, SCREEN_WIDTH - dev1NoticeW - 2);
    else dev1NoticeX = max(2, (SCREEN_WIDTH - dev1NoticeW) / 2);
  } else {
    dev1NoticeX = 12;
  }
  g_dev1NoticeDirty = false;
}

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
      display.setCursor(22, 25);
      display.print(F("Sensors Lab P01-12"));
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

static void drawDev1Header(const char* badge) {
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

static void drawDev1Footer(const char* statusTag) {
  display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(2, 55);
  display.print(wifiManager.getIpAddress());
  display.setCursor(104, 55);
  display.print(statusTag);
}

static void drawDev1ProjectAnim(uint8_t proj, uint8_t f) {
  const int cx = 107;
  const int cy = 32;
  if (proj == 1) {
    display.drawCircle(cx, cy + 8, 14, SSD1306_WHITE);
    display.drawCircle(cx, cy + 8, ((f % 3) + 1) * 4, SSD1306_WHITE);
    float ang = (f * 20 % 180) * 0.017453f;
    display.drawLine(cx, cy + 8, cx + (int)(cos(ang) * 13), (cy + 8) - (int)(sin(ang) * 13), SSD1306_WHITE);
  } else if (proj == 2) {
    display.drawRoundRect(cx - 10, 16, 20, 7, 3, SSD1306_WHITE);
    for (int i = 0; i < 3; i++) {
      int dy = 26 + ((f * 3 + i * 7) % 18);
      display.drawLine(cx - 7 + i * 7, dy, cx - 8 + i * 7, min(48, dy + 4), SSD1306_WHITE);
    }
  } else if (proj == 4 || proj == 8) {
    display.drawRoundRect(cx - 4, 15, 8, 22, 3, SSD1306_WHITE);
    display.fillCircle(cx, 41, 6, SSD1306_WHITE);
    int h = 6 + ((f % 5) * 2);
    display.fillRect(cx - 2, 36 - h, 4, h, SSD1306_WHITE);
  } else if (proj == 7) {
    display.fillCircle(cx, cy, 5, SSD1306_WHITE);
    for (int a = 0; a < 8; a++) {
      float rad = (a * 45 + (f % 2) * 22) * 0.017453f;
      display.drawLine(cx + cos(rad) * 8, cy + sin(rad) * 8, cx + cos(rad) * 13, cy + sin(rad) * 13, SSD1306_WHITE);
    }
  } else if (proj == 10) {
    int flk = (f % 4) - 2;
    display.drawRect(89, 15, 36, 34, SSD1306_WHITE);
    if (telemetryManager.data.smokeAlarmActive || telemetryManager.data.flameDetected) {
      display.fillTriangle(cx + flk, 17, cx - 10, 46, cx + 10, 46, SSD1306_WHITE);
    } else {
      display.drawTriangle(cx, 22, cx - 8, 45, cx + 8, 45, SSD1306_WHITE);
      display.drawCircle(cx + (f % 3) - 1, 18, 2, SSD1306_WHITE);
    }
  } else {
    display.drawRoundRect(cx - 12, 16, 24, 32, 3, SSD1306_WHITE);
    display.drawCircle(cx, cy, 3 + (f % 7), SSD1306_WHITE);
  }
}

void updateOledTelemetry() {
  if (!oledReady) return;
  unsigned long now = millis();

  if (g_dev1ActiveProject != 0 && (now - g_dev1LastHeartbeatMs > 15000)) {
    g_dev1ActiveProject = 0;
    g_dev1ActiveClientId = "";
  }

  if (g_dev1NoticeDirty) {
    recalcDev1Notice();
  }

  if (g_dev1ActiveProject != prevRenderedProj) {
    prevRenderedProj = g_dev1ActiveProject;
    if (g_dev1ActiveProject == 12) recalcDev1Notice();
    lastOledRedrawMs = 0;
  }

  if (g_dev1ActiveProject == 12) {
    unsigned long mInt = (g_dev1NoticeSpeed >= 4) ? 28 : ((g_dev1NoticeSpeed == 1) ? 65 : 38);
    if (dev1NoticeIsLong && g_dev1NoticeSpeed > 0 && (now - lastMarqueeMs >= mInt)) {
      lastMarqueeMs = now;
      dev1NoticeX -= g_dev1NoticeSpeed;
      if (dev1NoticeX < -(dev1NoticeW + 8)) dev1NoticeX = SCREEN_WIDTH;
    } else if (now - lastOledRedrawMs < 120) {
      return;
    }
  } else {
    unsigned long interval = (g_dev1ActiveProject == 0) ? 350 : 120;
    if (now - lastOledRedrawMs < interval) return;
  }

  lastOledRedrawMs = now;
  oledAnimFrame++;
  display.clearDisplay();
  display.setTextWrap(false);

  if (g_dev1ActiveProject == 0) {
    drawDev1Header("LAB");
    display.setTextSize(1);
    display.setCursor(10, 16);
    display.print(F("Device IP Address"));
    display.drawRoundRect(4, 26, 120, 14, 2, SSD1306_WHITE);
    display.setCursor(10, 29);
    display.print(wifiManager.getIpAddress());
    display.setCursor(4, 44);
    display.print(F("Waiting for Dashboard"));
    for (uint8_t i = 0; i < (oledAnimFrame % 4); i++) display.print('.');
    drawDev1Footer(wifiManager.isApMode() ? "AP" : "STA");
    display.display();
    return;
  }

  char badge[6];
  snprintf(badge, sizeof(badge), "P%02d", g_dev1ActiveProject);

  if (g_dev1ActiveProject == 12) {
    display.setTextSize(g_dev1NoticeFont);
    display.setTextColor(SSD1306_WHITE);
    if (g_dev1NoticeSpeed == 0 && dev1NoticeIsLong) {
      display.setTextWrap(true);
      display.setCursor(2, 16);
      display.print(g_dev1NoticeMsg);
      display.setTextWrap(false);
    } else {
      int msgY = (g_dev1NoticeFont == 1) ? 28 : ((g_dev1NoticeFont == 3) ? 18 : 23);
      display.setCursor(dev1NoticeX, msgY);
      display.print(g_dev1NoticeMsg);
    }
    display.fillRect(0, 0, 128, 12, SSD1306_BLACK);
    drawDev1Header(badge);
    display.fillRect(0, 52, 128, 12, SSD1306_BLACK);
    char nStat[10];
    if (g_dev1NoticeSpeed == 0) snprintf(nStat, sizeof(nStat), "STAT");
    else snprintf(nStat, sizeof(nStat), "SPD:%d", g_dev1NoticeSpeed);
    drawDev1Footer(nStat);
    display.display();
    return;
  }

  drawDev1Header(badge);
  const char* titles[12] = {
    "RADAR SCAN", "RAINWATCH AI", "TERRAIQ SOIL", "ATMOS AI",
    "AIR QUALITY", "GAS LEAK DET", "LIGHT LUX", "THERMOMETER",
    "WATER LEVEL", "FIRE & SMOKE", "TDS QUALITY", "NOTICE BOARD"
  };
  display.setTextSize(1);
  display.setCursor(2, 14);
  display.print(titles[g_dev1ActiveProject - 1]);
  display.drawLine(2, 23, 84, 23, SSD1306_WHITE);

  char l1[16] = "", l2[16] = "";
  const Device1Telemetry& d = telemetryManager.data;
  switch (g_dev1ActiveProject) {
    case 1:  snprintf(l1, sizeof(l1), "Dist: %.1fcm", d.radarDistanceCm); snprintf(l2, sizeof(l2), "Ang : %d deg", (int)d.radarAngleDeg); break;
    case 2:  snprintf(l1, sizeof(l1), "Rain: %.0f%%", d.rainIntensityPct); snprintf(l2, sizeof(l2), d.rainDetected ? "Status: WET" : "Status: DRY"); break;
    case 3:  snprintf(l1, sizeof(l1), "Moist: %.1f%%", d.soilMoisturePct); snprintf(l2, sizeof(l2), "ADC  : %d", d.soilRawAdc); break;
    case 4:  snprintf(l1, sizeof(l1), "Temp: %.1f C", d.dhtTempC); snprintf(l2, sizeof(l2), "Hum : %.1f %%", d.dhtHumidityPct); break;
    case 5:  snprintf(l1, sizeof(l1), "AQI: %d", d.mq135Aqi); snprintf(l2, sizeof(l2), "CO2: %.0fppm", d.mq135Co2Ppm); break;
    case 6:  snprintf(l1, sizeof(l1), "Gas: %.0fppm", d.mq2Ppm); snprintf(l2, sizeof(l2), d.mq2AlarmActive ? "ALARM: LEAK!" : "Status: SAFE"); break;
    case 7:  snprintf(l1, sizeof(l1), "Light: %.0f%%", d.ldrPercent); snprintf(l2, sizeof(l2), "Lux  : %.0f", d.ldrLuxEstimate); break;
    case 8:  snprintf(l1, sizeof(l1), "Temp: %.2fC", d.oneWireTempC); snprintf(l2, sizeof(l2), "Fahr: %.1fF", d.oneWireTempF); break;
    case 9:  snprintf(l1, sizeof(l1), "Lvl: %.0f%%", d.waterLevelPct); snprintf(l2, sizeof(l2), "Vol: %.0f L", d.waterVolumeLiters); break;
    case 10: snprintf(l1, sizeof(l1), "Smoke:%.0fppm", d.smokePpm); snprintf(l2, sizeof(l2), d.flameDetected ? "Flame: FIRE!" : (d.smokeAlarmActive ? "Alert: SMOKE!" : "Flame: SAFE")); break;
    case 11: snprintf(l1, sizeof(l1), "TDS : %.0fppm", d.tdsPpm); snprintf(l2, sizeof(l2), "Volt: %.2fV", d.tdsVoltageV); break;
    default: break;
  }

  display.setCursor(2, 27); display.print(l1);
  display.setCursor(2, 39); display.print(l2);
  drawDev1ProjectAnim(g_dev1ActiveProject, oledAnimFrame);
  drawDev1Footer("LIVE");
  display.display();
}

void setup() {
  Serial.begin(SERIAL_BAUD_RATE);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  delay(150);
  initOledDisplay();
  calibrationManager.begin();
  sensorManager.begin();
  wifiManager.begin();
  displayStartupIp(wifiManager.getIpAddress(), !wifiManager.isApMode(), 3500);
  webApiServer.begin();
  recalcDev1Notice();
  Serial.println(F("[SYSTEM] Device 1 Smart OLED Hub ready."));
}

void loop() {
  wifiManager.update();
  sensorManager.update();
  webApiServer.update();
  updateActiveProjectBuzzer();
  updateOledTelemetry();
}
