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

void loop() {
  // 1. Handle HTTP requests, Wi-Fi recovery, and Dashboard Inactivity Watchdog
  connectionManager.update();

  // 2. Poll ONLY the currently active project's genuine hardware sensors
  uint8_t activeProj = connectionManager.getActiveProject();
  if (activeProj > 0) {
    projectHandler.update(activeProj);
  }

  // 3. Render non-blocking 128x64 OLED display state machine & animations
  oledRenderer.update();
}
