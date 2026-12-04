#include "oled_renderer.h"
#include <Wire.h>
#include <math.h>

OledRenderer oledRenderer;

OledRenderer::OledRenderer()
  : _display(OLED_SCREEN_WIDTH, OLED_SCREEN_HEIGHT, &Wire, OLED_RESET_PIN),
    _ready(false),
    _state(OLED_STATE_BOOT),
    _activeProject(0),
    _ipAddress("192.168.4.1"),
    _isStation(false),
    _stateEnterMs(0),
    _lastDrawMs(0),
    _animFrame(0),
    _noticeX(128),
    _noticeMeasuredW(0),
    _noticeIsLong(false),
    _lastMarqueeMs(0)
{
}

bool OledRenderer::begin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);

  if (_display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR_PRIMARY) ||
      _display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR_SECONDARY)) {
    _ready = true;
    _display.setTextWrap(false);
    _display.setTextColor(SSD1306_WHITE);
    _display.clearDisplay();
    _display.display();
    return true;
  }
  _ready = false;
  Serial.println(F("[OLED] SSD1306 128x64 not detected at 0x3C/0x3D."));
  return false;
}

void OledRenderer::setNetworkInfo(const String& ip, bool isSta) {
  _ipAddress = ip;
  _isStation = isSta;
}

void OledRenderer::showBootAnimation() {
  if (!_ready) return;
  _state = OLED_STATE_BOOT;
  for (int pct = 0; pct <= 100; pct += 20) {
    _display.clearDisplay();
    _display.setTextWrap(false);
    _display.drawRoundRect(2, 2, 124, 60, 4, SSD1306_WHITE);

    _display.setTextSize(1);
    _display.setTextColor(SSD1306_WHITE);
    _display.setCursor(19, 12);
    _display.print(F("TechIoTWarriors"));

    _display.setCursor(25, 25);
    _display.print(F("IoT Smart Lab"));

    // Progress bar
    _display.drawRoundRect(16, 40, 96, 10, 2, SSD1306_WHITE);
    int fillW = map(pct, 0, 100, 0, 92);
    if (fillW > 0) _display.fillRect(18, 42, fillW, 6, SSD1306_WHITE);
    _display.display();
    delay(110);
  }
}

void OledRenderer::showWifiConnecting(const String& ssid, uint8_t step) {
  if (!_ready) return;
  _state = OLED_STATE_WIFI_CONNECTING;
  _display.clearDisplay();
  _display.setTextWrap(false);
  drawHeader("WIFI");

  _display.setTextColor(SSD1306_WHITE);
  _display.setTextSize(1);
  _display.setCursor(4, 18);
  _display.print(F("Connecting Wi-Fi..."));

  _display.setCursor(4, 30);
  String shortSsid = ssid.length() > 19 ? ssid.substring(0, 19) : ssid;
  _display.print(shortSsid);

  // Radiating Wi-Fi arc animation
  int cx = 108, cy = 42;
  _display.fillCircle(cx, cy, 2, SSD1306_WHITE);
  for (int r = 1; r <= 3; r++) {
    if ((step % 4) >= r) {
      _display.drawCircle(cx, cy, r * 4, SSD1306_WHITE);
    }
  }

  _display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  _display.setCursor(4, 55);
  _display.print(F("IoT Smart Lab v4.0"));
  _display.display();
}

void OledRenderer::showWifiDisconnected() {
  if (!_ready) return;
  _state = OLED_STATE_WIFI_DISCONNECTED;
  _display.clearDisplay();
  drawHeader("OFF");
  _display.setCursor(8, 22);
  _display.print(F("Wi-Fi Disconnected"));
  _display.setCursor(8, 35);
  _display.print(F("Retrying connection.."));
  drawFooter();
  _display.display();
}

void OledRenderer::showReconnecting() {
  if (!_ready) return;
  _state = OLED_STATE_RECONNECTING;
  _display.clearDisplay();
  drawHeader("SYNC");
  _display.setCursor(8, 22);
  _display.print(F("Reconnecting Wi-Fi"));
  _display.setCursor(8, 35);
  _display.print(F("Please wait..."));
  drawFooter();
  _display.display();
}

void OledRenderer::showIpSplash(const String& ip, bool isSta) {
  _ipAddress = ip;
  _isStation = isSta;
  _state = OLED_STATE_IP_SPLASH;
  _stateEnterMs = millis();

  if (!_ready) return;
  _display.clearDisplay();
  _display.setTextWrap(false);
  _display.fillRect(0, 0, 128, 13, SSD1306_WHITE);
  _display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  _display.setTextSize(1);
  _display.setCursor(19, 3);
  _display.print(F("TechIoTWarriors"));

  _display.setTextColor(SSD1306_WHITE);
  _display.setCursor(25, 17);
  _display.print(F("IoT Smart Lab"));

  _display.drawRoundRect(4, 29, 120, 17, 3, SSD1306_WHITE);
  _display.setCursor(10, 34);
  _display.print(F("IP: "));
  _display.print(_ipAddress);

  _display.setCursor(6, 52);
  _display.print(_isStation ? F("Wi-Fi Mode: STA") : F("Wi-Fi Mode: AP"));
  _display.display();
}

void OledRenderer::setWaitingScreen(const String& ip, bool isSta) {
  _ipAddress = ip;
  _isStation = isSta;
  _activeProject = 0;
  _state = OLED_STATE_WAITING;
  _stateEnterMs = millis();
  renderFrame();
}

void OledRenderer::setActiveProject(uint8_t projectNum) {
  _activeProject = projectNum;
  _state = OLED_STATE_ACTIVE_PROJECT;
  _stateEnterMs = millis();
  _animFrame = 0;
  if (projectNum == 12 || projectNum == 35) {
    recalcNoticeMetrics();
  }
  renderFrame();
}

void OledRenderer::showDashboardDisconnected() {
  _activeProject = 0;
  _state = OLED_STATE_DISCONNECTED;
  _stateEnterMs = millis();
  renderFrame();
}

void OledRenderer::notifyNoticeChanged() {
  recalcNoticeMetrics();
  if (_activeProject == 12 || _activeProject == 35) {
    renderFrame();
  }
}

void OledRenderer::recalcNoticeMetrics() {
  if (!_ready) return;
  _display.setTextSize(projectHandler.data.noticeFontSize);
  _display.setTextWrap(false);
  int16_t x1, y1; uint16_t w, h;
  _display.getTextBounds(projectHandler.data.noticeMessage, 0, 0, &x1, &y1, &w, &h);
  _noticeMeasuredW = (int)w;
  _noticeIsLong = (_noticeMeasuredW > 120);

  if (!_noticeIsLong || projectHandler.data.noticeScrollSpeed == 0) {
    if (projectHandler.data.noticeAlign == "left") {
      _noticeX = 2;
    } else if (projectHandler.data.noticeAlign == "right") {
      _noticeX = max(2, OLED_SCREEN_WIDTH - _noticeMeasuredW - 2);
    } else {
      _noticeX = max(2, (OLED_SCREEN_WIDTH - _noticeMeasuredW) / 2);
    }
  } else {
    _noticeX = 12;
  }
}

void OledRenderer::update() {
  if (!_ready) return;
  unsigned long now = millis();

  // Transition from Startup IP Splash -> Waiting Screen after 3.5s
  if (_state == OLED_STATE_IP_SPLASH && (now - _stateEnterMs >= IP_SPLASH_DURATION_MS)) {
    setWaitingScreen(_ipAddress, _isStation);
    return;
  }

  // Transition from Disconnected Banner -> Waiting Screen after 1.8s
  if (_state == OLED_STATE_DISCONNECTED && (now - _stateEnterMs >= DISCONNECT_NOTICE_MS)) {
    setWaitingScreen(_ipAddress, _isStation);
    return;
  }

  // Keep active project layout + animation visible even if a sensor is not wired yet
  if (_state == OLED_STATE_SENSOR_ERROR && _activeProject > 0) {
    _state = OLED_STATE_ACTIVE_PROJECT;
  }

  // Notice Board fast marquee timing
  if (_state == OLED_STATE_ACTIVE_PROJECT && (_activeProject == 12 || _activeProject == 35)) {
    int spd = projectHandler.data.noticeScrollSpeed;
    unsigned long mInterval = (spd >= 4) ? 28 : ((spd == 1) ? 65 : 38);
    if (_noticeIsLong && spd > 0 && (now - _lastMarqueeMs >= mInterval)) {
      _lastMarqueeMs = now;
      _noticeX -= spd;
      if (_noticeX < -(_noticeMeasuredW + 8)) _noticeX = OLED_SCREEN_WIDTH;
      renderFrame();
      return;
    }
  }

  // Standard animation & telemetry redraw cadence
  unsigned long interval = (_state == OLED_STATE_WAITING) ? 350 : OLED_ANIM_INTERVAL_MS;
  if (now - _lastDrawMs >= interval) {
    _lastDrawMs = now;
    _animFrame++;
    renderFrame();
  }
}

void OledRenderer::drawHeader(const char* rightBadge) {
  _display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  _display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  _display.setTextSize(1);
  _display.setTextWrap(false);
  _display.setCursor(3, 2);
  _display.print(F("TechIoTWarriors"));

  if (rightBadge && rightBadge[0] != '\0') {
    int len = strlen(rightBadge);
    int rx = max(96, 126 - len * 6);
    _display.setCursor(rx, 2);
    _display.print(rightBadge);
  }
  _display.setTextColor(SSD1306_WHITE);
}

void OledRenderer::drawFooter() {
  _display.drawLine(0, 52, 127, 52, SSD1306_WHITE);
  _display.setTextColor(SSD1306_WHITE);
  _display.setTextSize(1);
  _display.setTextWrap(false);
  _display.setCursor(2, 55);
  _display.print(_ipAddress);

  _display.setCursor(104, 55);
  if (_state == OLED_STATE_ACTIVE_PROJECT) {
    _display.print(F("LIVE"));
  } else if (_state == OLED_STATE_SENSOR_ERROR) {
    _display.print(F("ERR!"));
  } else {
    _display.print(_isStation ? F("STA") : F("AP"));
  }
}

void OledRenderer::renderFrame() {
  if (!_ready) return;
  _display.clearDisplay();
  _display.setTextWrap(false);
  _display.setTextColor(SSD1306_WHITE);

  switch (_state) {
    case OLED_STATE_WAITING:
      renderWaitingScreen();
      break;
    case OLED_STATE_DISCONNECTED:
      renderDisconnectedScreen();
      break;
    case OLED_STATE_SENSOR_ERROR:
      renderSensorErrorScreen(getProjectMeta(_activeProject));
      break;
    case OLED_STATE_ACTIVE_PROJECT:
      renderActiveProjectScreen();
      break;
    default:
      renderWaitingScreen();
      break;
  }
  _display.display();
}

void OledRenderer::renderWaitingScreen() {
  drawHeader("LAB");
  _display.setTextSize(1);
  _display.setCursor(10, 16);
  _display.print(F("Device IP Address"));

  _display.drawRoundRect(4, 26, 120, 14, 2, SSD1306_WHITE);
  _display.setCursor(10, 29);
  _display.print(_ipAddress);

  // Subtle animated dots on Waiting line
  _display.setCursor(4, 44);
  _display.print(F("Waiting for Dashboard"));
  uint8_t dots = _animFrame % 4;
  for (uint8_t i = 0; i < dots; i++) _display.print('.');

  drawFooter();
}

void OledRenderer::renderDisconnectedScreen() {
  drawHeader("END");
  _display.drawRect(8, 18, 112, 28, SSD1306_WHITE);
  _display.setTextSize(1);
  _display.setCursor(34, 23);
  _display.print(F("Dashboard"));
  _display.setCursor(28, 34);
  _display.print(F("Disconnected"));
  drawFooter();
}

void OledRenderer::renderSensorErrorScreen(const ProjectMeta* meta) {
  char badge[6] = "ERR";
  if (meta) snprintf(badge, sizeof(badge), "P%02d", meta->id);
  drawHeader(badge);

  // Flashing warning triangle icon on left
  if (_animFrame % 2 == 0) {
    _display.drawTriangle(16, 18, 4, 42, 28, 42, SSD1306_WHITE);
    _display.drawLine(16, 25, 16, 34, SSD1306_WHITE);
    _display.drawPixel(16, 38, SSD1306_WHITE);
  } else {
    _display.fillTriangle(16, 18, 4, 42, 28, 42, SSD1306_WHITE);
    _display.drawLine(16, 25, 16, 34, SSD1306_BLACK);
    _display.drawPixel(16, 38, SSD1306_BLACK);
  }

  _display.setTextSize(1);
  _display.setCursor(34, 17);
  _display.print(meta ? meta->shortTitle : "SENSOR FAULT");
  _display.setCursor(34, 28);
  _display.print(F("Sensor Error:"));
  _display.setCursor(34, 39);
  String err = String(projectHandler.data.errorMsg);
  if (err.length() == 0) err = "Check Wiring";
  if (err.length() > 15) err = err.substring(0, 15);
  _display.print(err);

  drawFooter();
}

void OledRenderer::renderNoticeBoardBody(uint8_t projectNum) {
  char badge[6];
  snprintf(badge, sizeof(badge), "P%02d", projectNum);
  drawHeader(badge);

  _display.setTextSize(projectHandler.data.noticeFontSize);
  _display.setTextWrap(false);
  int msgY = (projectHandler.data.noticeFontSize == 1) ? 28 : ((projectHandler.data.noticeFontSize == 3) ? 18 : 23);
  _display.setCursor(_noticeX, msgY);
  _display.print(projectHandler.data.noticeMessage);

  // Re-mask header and footer zones cleanly so large fonts never bleed outside Y: 12..51
  _display.fillRect(0, 0, 128, 12, SSD1306_BLACK);
  drawHeader(badge);
  _display.fillRect(0, 52, 128, 12, SSD1306_BLACK);
  drawFooter();
}

void OledRenderer::renderActiveProjectScreen() {
  const ProjectMeta* meta = getProjectMeta(_activeProject);
  if (!meta) {
    renderWaitingScreen();
    return;
  }

  if (_activeProject == 12 || _activeProject == 35) {
    renderNoticeBoardBody(_activeProject);
    return;
  }

  char badge[6];
  snprintf(badge, sizeof(badge), "P%02d", _activeProject);
  drawHeader(badge);

  // Left Region (X: 2..85) reserved for clean text telemetry
  _display.setTextSize(1);
  _display.setCursor(2, 14);
  _display.print(meta->shortTitle);
  _display.drawLine(2, 23, 84, 23, SSD1306_WHITE);

  const ActiveTelemetry& d = projectHandler.data;
  char l1[16] = "", l2[16] = "";

  switch (_activeProject) {
    case 1:
      snprintf(l1, sizeof(l1), "Dist: %.1fcm", d.distanceCm);
      snprintf(l2, sizeof(l2), "Ang : %d deg", (int)d.radarAngleDeg);
      break;
    case 2:
      snprintf(l1, sizeof(l1), "Rain: %.0f%%", d.rainIntensityPct);
      snprintf(l2, sizeof(l2), d.rainDetected ? "Status: WET" : "Status: DRY");
      break;
    case 3:
      snprintf(l1, sizeof(l1), "Moist: %.1f%%", d.soilMoisturePct);
      snprintf(l2, sizeof(l2), "ADC  : %d", d.rawAdc);
      break;
    case 4:
      snprintf(l1, sizeof(l1), "Temp: %.1f C", d.tempC);
      snprintf(l2, sizeof(l2), "Hum : %.1f %%", d.humidityPct);
      break;
    case 5:
      snprintf(l1, sizeof(l1), "AQI: %d", d.aqi);
      snprintf(l2, sizeof(l2), "CO2: %.0fppm", d.co2Ppm);
      break;
    case 6:
      snprintf(l1, sizeof(l1), "Gas: %.0fppm", d.gasPpm);
      snprintf(l2, sizeof(l2), d.gasAlarm ? "ALARM: LEAK!" : "Status: SAFE");
      break;
    case 7:
      snprintf(l1, sizeof(l1), "Light: %.0f%%", d.ldrPercent);
      snprintf(l2, sizeof(l2), "Lux  : %.0f", d.ldrLux);
      break;
    case 8:
      snprintf(l1, sizeof(l1), "Temp: %.2fC", d.tempC);
      snprintf(l2, sizeof(l2), "Fahr: %.1fF", d.tempF);
      break;
    case 9:
      snprintf(l1, sizeof(l1), "Lvl: %.0f%%", d.waterLevelPct);
      snprintf(l2, sizeof(l2), "Vol: %.0f L", d.waterLiters);
      break;
    case 10:
      snprintf(l1, sizeof(l1), "Smoke: %.0fppm", d.gasPpm);
      snprintf(l2, sizeof(l2), d.flameDetected ? "Flame: FIRE!" : (d.gasAlarm ? "Alert: SMOKE!" : "Flame: SAFE"));
      break;
    case 29:
      snprintf(l1, sizeof(l1), "Flow: %.2fL/m", d.flowRateLpm);
      snprintf(l2, sizeof(l2), "Tot : %.2f L", d.totalLiters);
      break;
    case 11:
      snprintf(l1, sizeof(l1), "TDS : %.0fppm", d.tdsPpm);
      snprintf(l2, sizeof(l2), "Volt: %.2fV", d.voltage);
      break;
    case 13:
      snprintf(l1, sizeof(l1), "Soil: %.0f%%", d.soilMoisturePct);
      snprintf(l2, sizeof(l2), "Pump: %s", d.relays[0] ? "ON" : "OFF");
      break;
    case 14:
      snprintf(l1, sizeof(l1), "Tank: %.0f%%", d.waterLevelPct);
      snprintf(l2, sizeof(l2), "Pump: %s", d.relays[1] ? "ON" : "OFF");
      break;
    case 15:
      snprintf(l1, sizeof(l1), "PWM : %d%%", d.pwmPercent);
      snprintf(l2, sizeof(l2), "Lux : %.0f", d.ldrLux);
      break;
    case 16:
      snprintf(l1, sizeof(l1), "R1:%s R2:%s", d.relays[0]?"ON":"--", d.relays[1]?"ON":"--");
      snprintf(l2, sizeof(l2), "R3:%s R4:%s", d.relays[2]?"ON":"--", d.relays[3]?"ON":"--");
      break;
    case 17:
      snprintf(l1, sizeof(l1), "Speed: %d%%", d.pwmPercent);
      snprintf(l2, sizeof(l2), "RPM  : %d", d.fanRpm);
      break;
    case 18:
      snprintf(l1, sizeof(l1), "T:%.1fC H:%.0f%%", d.tempC, d.humidityPct);
      snprintf(l2, sizeof(l2), "Fan  : %s", d.relays[6] ? "ON" : "OFF");
      break;
    case 19:
      snprintf(l1, sizeof(l1), "Door: %s", d.doorOpen ? "OPEN" : "SHUT");
      snprintf(l2, sizeof(l2), "Prox: %.0fcm", d.distanceCm);
      break;
    case 20:
      snprintf(l1, sizeof(l1), "Servo: %d deg", d.servoAngle);
      snprintf(l2, sizeof(l2), "PWM  : ACTIVE");
      break;
    case 21:
      snprintf(l1, sizeof(l1), "Spd: %d%%", d.motorSpeed);
      snprintf(l2, sizeof(l2), "Dir: %s", d.motorDir > 0 ? "FWD" : (d.motorDir < 0 ? "REV" : "STOP"));
      break;
    case 22:
      snprintf(l1, sizeof(l1), "Step: %ld", d.stepperCurrent);
      snprintf(l2, sizeof(l2), "Tgt : %ld", d.stepperTarget);
      break;
    case 23:
      snprintf(l1, sizeof(l1), "1-4:%d%d%d%d", d.relays[0], d.relays[1], d.relays[2], d.relays[3]);
      snprintf(l2, sizeof(l2), "5-8:%d%d%d%d", d.relays[4], d.relays[5], d.relays[6], d.relays[7]);
      break;
    case 24:
      snprintf(l1, sizeof(l1), "T:%.1fC M:%.0f%%", d.tempC, d.soilMoisturePct);
      snprintf(l2, sizeof(l2), "F:%s P:%s", d.relays[6]?"ON":"0", d.relays[7]?"ON":"0");
      break;
    case 25:
      snprintf(l1, sizeof(l1), "Bay: %.0fcm", d.distanceCm);
      snprintf(l2, sizeof(l2), "Gate:%s", d.barrierOpen ? "OPEN" : "SHUT");
      break;
    case 26:
      snprintf(l1, sizeof(l1), "Scan Ready");
      snprintf(l2, sizeof(l2), "UID:%s", d.lastRfidUid);
      break;
    case 27:
      snprintf(l1, sizeof(l1), "Lock:%s", d.doorUnlocked ? "OPEN" : "LOCK");
      snprintf(l2, sizeof(l2), "UID:%s", d.lastRfidUid);
      break;
    case 28:
      snprintf(l1, sizeof(l1), "Fill: %d%%", d.dustbinFillPct);
      snprintf(l2, sizeof(l2), "Lid : %s", d.lidOpen ? "OPEN" : "SHUT");
      break;
    case 30:
      snprintf(l1, sizeof(l1), d.alarmArmed ? "State: ARMED" : "State: DISARM");
      snprintf(l2, sizeof(l2), d.pirMotion ? "ALERT: MOTION!" : "Zone: CLEAR");
      break;
    case 31:
      snprintf(l1, sizeof(l1), "Inside: %d", d.occupancy);
      snprintf(l2, sizeof(l2), "I:%d O:%d", d.visitorIn, d.visitorOut);
      break;
    case 32:
      snprintf(l1, sizeof(l1), "%.0fV %.2fA", d.acVoltage, d.acCurrent);
      snprintf(l2, sizeof(l2), "%.0fW %.2fkWh", d.acPower, d.acEnergyKwh);
      break;
    case 33:
      snprintf(l1, sizeof(l1), "Volt: %.2fV", d.batteryVolts);
      snprintf(l2, sizeof(l2), "SoC : %d%%", d.batterySocPct);
      break;
    case 34:
      snprintf(l1, sizeof(l1), "%.2fV %.0fmA", d.solarBusV, d.solarCurrentMa);
      snprintf(l2, sizeof(l2), "Pwr: %.2f W", d.solarPowerW);
      break;
    case 36:
      snprintf(l1, sizeof(l1), "State: %s", d.mmwaveState == 0 ? "VACANT" : (d.mmwaveState == 1 ? "MOVING" : "STILL"));
      snprintf(l2, sizeof(l2), "Dist : %.2fm", d.mmwaveDistM);
      break;
  }

  if (!d.sensorHealthy) {
    String err = String(d.errorMsg);
    if (err.length() == 0) err = "Check Wiring";
    if (err.length() > 14) err = err.substring(0, 14);
    snprintf(l1, sizeof(l1), "NO SENSOR DATA");
    snprintf(l2, sizeof(l2), "%s", err.c_str());
  }

  _display.setCursor(2, 27);
  _display.print(l1);
  _display.setCursor(2, 39);
  _display.print(l2);

  // Right Region (X: 88..126, Y: 14..50) Project-Specific Vector Animation
  drawProjectAnimation(meta->animType, _animFrame);

  drawFooter();
}

void OledRenderer::drawProjectAnimation(ProjectAnimType animType, uint8_t f) {
  // Animation Canvas Bounding Box: center (107, 32), radius <= 16px (strictly within X: 88..126, Y: 14..50)
  const int cx = 107;
  const int cy = 32;

  switch (animType) {
    case ANIM_RADAR:
    case ANIM_MMWAVE_RINGS: {
      _display.drawCircle(cx, cy + 8, 15, SSD1306_WHITE);
      _display.drawCircle(cx, cy + 8, ((f % 3) + 1) * 4, SSD1306_WHITE);
      float ang = (f * 20 % 180) * 0.017453f;
      int lx = cx + (int)(cos(ang) * 14);
      int ly = (cy + 8) - (int)(sin(ang) * 14);
      _display.drawLine(cx, cy + 8, lx, ly, SSD1306_WHITE);
      break;
    }

    case ANIM_RAIN: {
      _display.drawRoundRect(cx - 10, 16, 20, 7, 3, SSD1306_WHITE);
      for (int i = 0; i < 3; i++) {
        int dy = 26 + ((f * 3 + i * 7) % 18);
        int dx = (cx - 7) + i * 7;
        _display.drawLine(dx, dy, dx - 1, min(48, dy + 4), SSD1306_WHITE);
      }
      break;
    }

    case ANIM_SOIL:
    case ANIM_PLANT_PUMP: {
      _display.drawRect(cx - 9, 20, 18, 26, SSD1306_WHITE);
      int pct = (int)constrain(projectHandler.data.soilMoisturePct, 0.0f, 100.0f);
      int h = map(pct, 0, 100, 2, 22);
      _display.fillRect(cx - 7, 44 - h, 14, h, SSD1306_WHITE);
      if (f % 4 < 2) _display.drawCircle(cx, 16, 2, SSD1306_WHITE);
      break;
    }

    case ANIM_CLIMATE:
    case ANIM_THERMOMETER: {
      _display.drawRoundRect(cx - 4, 15, 8, 22, 3, SSD1306_WHITE);
      _display.fillCircle(cx, 41, 6, SSD1306_WHITE);
      int h = 6 + ((f % 5) * 2);
      _display.fillRect(cx - 2, 36 - h, 4, h, SSD1306_WHITE);
      break;
    }

    case ANIM_AIR_PARTICLES:
    case ANIM_GAS_PLUME:
    case ANIM_TDS_BUBBLES: {
      _display.drawRoundRect(cx - 12, 16, 24, 32, 3, SSD1306_WHITE);
      for (int i = 0; i < 4; i++) {
        int py = 44 - ((f * 2 + i * 8) % 24);
        int px = cx - 7 + ((i * 5 + (f % 3)) % 14);
        _display.fillCircle(px, py, 2, SSD1306_WHITE);
      }
      break;
    }

    case ANIM_SUNLIGHT:
    case ANIM_STREET_LAMP:
    case ANIM_SOLAR_PANEL: {
      _display.fillCircle(cx, cy, 5, SSD1306_WHITE);
      for (int a = 0; a < 8; a++) {
        float rad = (a * 45 + (f % 2) * 22) * 0.017453f;
        _display.drawLine(cx + cos(rad) * 8, cy + sin(rad) * 8,
                          cx + cos(rad) * 13, cy + sin(rad) * 13, SSD1306_WHITE);
      }
      break;
    }

    case ANIM_WATER_TANK: {
      _display.drawRect(cx - 11, 16, 22, 32, SSD1306_WHITE);
      int pct = (int)constrain(projectHandler.data.waterLevelPct, 5.0f, 100.0f);
      int h = map(pct, 0, 100, 2, 28);
      int topY = 46 - h;
      _display.fillRect(cx - 9, topY + 2, 18, max(0, h - 2), SSD1306_WHITE);
      for (int x = cx - 9; x < cx + 9; x += 4) {
        _display.drawPixel(x, topY + ((f + x) % 2), SSD1306_WHITE);
      }
      break;
    }

    case ANIM_WATER_FLOW: {
      _display.drawRect(cx - 14, cy - 8, 28, 16, SSD1306_WHITE);
      int off = (f * 3) % 8;
      for (int x = cx - 12 + off; x < cx + 12; x += 8) {
        _display.drawLine(x, cy - 3, min(cx + 12, x + 4), cy, SSD1306_WHITE);
        _display.drawLine(x, cy + 3, min(cx + 12, x + 4), cy, SSD1306_WHITE);
      }
      break;
    }

    case ANIM_FAN_ROTOR:
    case ANIM_MOTOR_SPIN:
    case ANIM_STEPPER_DIAL:
    case ANIM_SERVO_DIAL: {
      _display.drawCircle(cx, cy, 14, SSD1306_WHITE);
      float base = (animType == ANIM_SERVO_DIAL)
        ? (projectHandler.data.servoAngle * 0.017453f)
        : ((f * 30) * 0.017453f);
      int blades = (animType == ANIM_SERVO_DIAL) ? 1 : 3;
      for (int b = 0; b < blades; b++) {
        float a = base + b * 2.094f;
        _display.drawLine(cx, cy, cx + cos(a) * 12, cy + sin(a) * 12, SSD1306_WHITE);
      }
      _display.fillCircle(cx, cy, 2, SSD1306_WHITE);
      break;
    }

    case ANIM_RELAY_GRID: {
      for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 4; c++) {
          int idx = r * 4 + c;
          int rx = 91 + c * 9;
          int ry = 22 + r * 11;
          if (projectHandler.data.relays[idx]) _display.fillRect(rx, ry, 7, 8, SSD1306_WHITE);
          else _display.drawRect(rx, ry, 7, 8, SSD1306_WHITE);
        }
      }
      break;
    }

    case ANIM_BATTERY_CELLS: {
      _display.drawRect(cx - 10, 18, 20, 28, SSD1306_WHITE);
      _display.fillRect(cx - 4, 15, 8, 3, SSD1306_WHITE);
      int bars = map(constrain(projectHandler.data.batterySocPct, 0, 100), 0, 100, 0, 4);
      for (int b = 0; b < bars; b++) {
        _display.fillRect(cx - 7, 40 - b * 5, 14, 3, SSD1306_WHITE);
      }
      break;
    }

    case ANIM_FIRE_FLAME: {
      int flk = (f % 4) - 2;
      _display.drawRect(89, 15, 36, 34, SSD1306_WHITE);
      if (projectHandler.data.flameDetected || projectHandler.data.gasAlarm) {
        _display.fillTriangle(cx + flk, 17, cx - 10, 46, cx + 10, 46, SSD1306_WHITE);
        _display.fillTriangle(cx - flk, 28, cx - 4, 46, cx + 4, 46, SSD1306_BLACK);
      } else {
        _display.drawTriangle(cx, 22, cx - 8, 45, cx + 8, 45, SSD1306_WHITE);
        _display.drawCircle(cx + (f % 3) - 1, 18, 2, SSD1306_WHITE);
      }
      break;
    }

    case ANIM_AC_SINEWAVE: {
      _display.drawRect(89, 16, 36, 32, SSD1306_WHITE);
      for (int x = 91; x < 123; x++) {
        int y = cy + (int)(sin((x - 91 + f * 3) * 0.35f) * 10);
        _display.drawPixel(x, y, SSD1306_WHITE);
      }
      break;
    }

    default: {
      // Dynamic pulse/door/gate/lock/bell indicator
      _display.drawRoundRect(cx - 13, 17, 26, 30, 4, SSD1306_WHITE);
      int r = 3 + (f % 8);
      _display.drawCircle(cx, cy, r, SSD1306_WHITE);
      break;
    }
  }
}
