/**
 * =============================================================================
 * TECH IOT WARRIORS — UNIFIED 36-PROJECT SMART OLED LAB FIRMWARE
 * =============================================================================
 * Compatible Boards : ESP8266 NodeMCU (ESP-12E/12F) & ESP32 DevKit
 * OLED Display      : 0.96" SSD1306 I2C (128x64)
 * Architecture      :
 *   DeviceManager -> DashboardConnectionManager -> ProjectSelector ->
 *   ProjectDataHandler -> OledRenderer
 *
 * Behaviour:
 *   1. Boot Animation + "TechIoTWarriors / IoT Smart Lab"
 *   2. Wi-Fi STA Connect (with non-blocking SoftAP fallback: TechIoTW_SmartLab)
 *   3. Startup IP Splash (3.5s) -> Default Waiting Screen with Device IP
 *   4. When any of the 36 web dashboards connects with the ESP IP, OLED switches
 *      exclusively to that project's live sensor/actuator view + animation.
 *   5. Switching dashboards seamlessly switches OLED without rebooting.
 *   6. Disconnecting (or heartbeat timeout) returns OLED to Waiting + IP screen.
 * =============================================================================
 */

#include <Arduino.h>
#include "config.h"
#include "project_registry.h"
#include "sensor_drivers.h"
#include "oled_renderer.h"
#include "web_server_manager.h"

void setup() {
  Serial.begin(SERIAL_BAUD_RATE);
  delay(120);

  Serial.println();
  Serial.println(F("========================================================="));
  Serial.println(F("  TECH IOT WARRIORS — UNIFIED 36-PROJECT SMART OLED LAB"));
  Serial.println(F("  Board: " BOARD_ARCH_NAME " | Version: v" FIRMWARE_VERSION));
  Serial.println(F("========================================================="));

  // 1. Initialize OLED & Play Boot Animation
  oledRenderer.begin();
  oledRenderer.showBootAnimation();

  // 2. Initialize Real Hardware Subsystems & Persistent Calibration
  projectHandler.begin();

  // 3. Connect Wi-Fi & Start REST API + Project Selector Server
  connectionManager.begin();

  // 4. Display Startup IP Splash (automatically transitions to Waiting Screen after 3.5s)
  oledRenderer.showIpSplash(connectionManager.getIpAddress(), connectionManager.isStationMode());
}

static uint8_t prevUnifiedProj = 0;
static unsigned long unifiedChirpUntilMs = 0;

static void updateUnifiedBuzzer(uint8_t activeProj) {
  unsigned long now = millis();
  if (activeProj != prevUnifiedProj) {
    prevUnifiedProj = activeProj;
    if (activeProj > 0) unifiedChirpUntilMs = now + 85;
  }

#if defined(ESP8266)
  // On ESP8266 GPIO14 (D5) is shared with PWM/Flow/UART on specific projects
  if (activeProj == 15 || activeProj == 17 || activeProj == 21 || activeProj == 22 || activeProj == 29 || activeProj == 32 || activeProj == 36) {
    return;
  }
#endif

  pinMode(PIN_BUZZER_ALERT, OUTPUT);
  if (activeProj == 0) {
    digitalWrite(PIN_BUZZER_ALERT, LOW);
    return;
  }
  if (now < unifiedChirpUntilMs) {
    digitalWrite(PIN_BUZZER_ALERT, HIGH);
    return;
  }

  const ActiveTelemetry& d = projectHandler.data;
  bool shouldBuzz = false;
  uint16_t onMs = 150, periodMs = 1000;
  switch (activeProj) {
    case 1:  if (d.sensorHealthy && d.distanceCm > 0 && d.distanceCm <= 30.0f) { shouldBuzz = true; onMs = 70; periodMs = (d.distanceCm <= 12.0f) ? 200 : 500; } break;
    case 2:  if (d.rainDetected || d.rainIntensityPct >= 25.0f) { shouldBuzz = true; onMs = 120; periodMs = 1400; } break;
    case 3:  if (d.sensorHealthy && d.soilMoisturePct < 20.0f) { shouldBuzz = true; onMs = 120; periodMs = 1800; } break;
    case 4:  if (d.sensorHealthy && (d.tempC >= 38.0f || d.heatIndexC >= 40.0f)) { shouldBuzz = true; onMs = 150; periodMs = 1200; } break;
    case 5:  if (d.sensorHealthy && d.aqi >= 150) { shouldBuzz = true; onMs = 220; periodMs = (d.aqi >= 250) ? 450 : 900; } break;
    case 6:  if (d.sensorHealthy && d.gasAlarm) { shouldBuzz = true; onMs = 180; periodMs = 360; } break;
    case 7:  if (d.ldrPercent < 10.0f) { shouldBuzz = true; onMs = 70; periodMs = 2500; } break;
    case 8:  if (d.sensorHealthy && (d.tempC >= 45.0f || d.tempC <= 2.0f)) { shouldBuzz = true; onMs = 180; periodMs = 800; } break;
    case 9:  if (d.sensorHealthy && (d.waterLevelPct >= 92.0f || d.waterLevelPct <= 10.0f)) { shouldBuzz = true; onMs = 200; periodMs = 600; } break;
    case 10: if (d.flameDetected || d.gasAlarm) { shouldBuzz = true; onMs = 120; periodMs = 240; } break;
    case 11: if (d.sensorHealthy && d.tdsPpm >= 500.0f) { shouldBuzz = true; onMs = 180; periodMs = 1000; } break;
    case 30: if (d.sirenActive) { shouldBuzz = true; onMs = 150; periodMs = 300; } break;
    default: shouldBuzz = false; break;
  }

  digitalWrite(PIN_BUZZER_ALERT, (shouldBuzz && (now % periodMs) < onMs) ? HIGH : LOW);
}

void loop() {
  // 1. Handle HTTP requests, Wi-Fi recovery, and Dashboard Inactivity Watchdog
  connectionManager.update();

  // 2. Poll ONLY the currently active project's genuine hardware sensors
  uint8_t activeProj = connectionManager.getActiveProject();
  if (activeProj > 0) {
    projectHandler.update(activeProj);
  }
  updateUnifiedBuzzer(activeProj);

  // 3. Render non-blocking 128x64 OLED display state machine & animations
  oledRenderer.update();
}
