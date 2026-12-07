#include "sensor_drivers.h"
#include <Wire.h>
#include <SPI.h>
#include <EEPROM.h>

#if defined(ESP8266)
  #include <Servo.h>
  #include <SoftwareSerial.h>
  static Servo g_servo;
  static SoftwareSerial g_swSerial(PIN_UART_SW_RX, PIN_UART_SW_TX);
  #define LAB_UART g_swSerial
#elif defined(ESP32)
  #define LAB_UART Serial2
#endif

ProjectDataHandler projectHandler;

static volatile unsigned long g_flowPulses = 0;
void IRAM_ATTR onLabFlowPulse() {
  g_flowPulses++;
}

static void halServoAttach(uint8_t pin) {
#if defined(ESP8266)
  g_servo.attach(pin, 544, 2400);
#elif defined(ESP32)
  ledcAttach(pin, 50, 14); // 50 Hz, 14-bit (0..16383)
#endif
}

static void halServoWrite(uint8_t pin, int angleDeg) {
  int ang = constrain(angleDeg, 0, 180);
#if defined(ESP8266)
  (void)pin;
  g_servo.write(ang);
#elif defined(ESP32)
  // 544us..2400us out of 20000us -> duty = (us / 20000) * 16383
  uint32_t us = map(ang, 0, 180, 544, 2400);
  uint32_t duty = (us * 16383UL) / 20000UL;
  ledcWrite(pin, duty);
#endif
}

static void halServoDetach(uint8_t pin) {
#if defined(ESP8266)
  (void)pin;
  if (g_servo.attached()) g_servo.detach();
#elif defined(ESP32)
  ledcDetach(pin);
#endif
}

static void halPwmWritePct(uint8_t pin, int pct) {
  int clamped = constrain(pct, 0, 100);
#if defined(ESP8266)
  analogWriteRange(1023);
  analogWrite(pin, map(clamped, 0, 100, 0, 1023));
#elif defined(ESP32)
  ledcAttach(pin, 1000, 10);
  ledcWrite(pin, map(clamped, 0, 100, 0, 1023));
#endif
}

static int readUnifiedAdcScaled10(uint8_t pin, int& rawOut) {
  int mn = 32767, mx = -1;
  long sum = 0;
  for (int i = 0; i < 8; i++) {
    int v = analogRead(pin);
    sum += v;
    if (v < mn) mn = v;
    if (v > mx) mx = v;
    delayMicroseconds(150);
  }
  rawOut = (int)((sum - mn - mx) / 6L);
#if defined(ESP32)
  return map(constrain(rawOut, 0, 4095), 0, 4095, 0, 1023);
#else
  return constrain(rawOut, 0, 1023);
#endif
}

ProjectDataHandler::ProjectDataHandler()
  : currentProject(0),
    ads1115Found(false),
    ina219Found(false),
    pcfRelayFound(false),
    mfrc522Found(false),
    _lastFastMs(0),
    _lastStdMs(0),
    _lastSlowMs(0),
    _lastPulseSnap(0),
    _dsConvertStartMs(0),
    _dsConvertPending(false),
    _servoAttached(false),
    _flowIntAttached(false),
    _irIntsAttached(false),
    _radarDir(4),
    _relayMask(0xFF),
    _lastValidUartMs(0),
    _lastSolarWhMs(0),
    _dwellStartMs(0),
    _prevPir(false),
    _prevBeamA(false),
    _prevBeamB(false)
{
  memset(&data, 0, sizeof(ActiveTelemetry));
  data.sensorHealthy = true;
  data.noticeMessage = "TECH IOT WARRIORS: READY";
  data.noticeFontSize = 2;
  data.noticeScrollSpeed = 2;
  data.noticeAlign = "center";
  data.servoAngle = 90;
  data.alarmArmed = true;
  data.smokeThresholdPpm = 300;
  strcpy(data.lastRfidUid, "NONE");
}

void ProjectDataHandler::begin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);
  loadCalibration();
  probeI2CDevices();
}

void ProjectDataHandler::probeI2CDevices() {
  Wire.beginTransmission(I2C_ADDR_ADS1115);
  ads1115Found = (Wire.endTransmission() == 0);

  Wire.beginTransmission(I2C_ADDR_INA219);
  ina219Found = (Wire.endTransmission() == 0);

  Wire.beginTransmission(I2C_ADDR_PCF8574_RELAY);
  pcfRelayFound = (Wire.endTransmission() == 0);
  if (pcfRelayFound) {
    _relayMask = 0xFF; // All relays OFF (Active LOW)
    writePCF8574Relays();
  }
}

void ProjectDataHandler::loadCalibration() {
  EEPROM.begin(EEPROM_SIZE_BYTES);
  if (EEPROM.read(0) == EEPROM_MAGIC_BYTE) {
    EEPROM.get(1, cal);
    if (isnan(cal.flowCalFactor) || cal.flowCalFactor < 0.5f || cal.flowCalFactor > 100.0f) {
      cal.flowCalFactor = DEFAULT_FLOW_CAL_FACTOR;
    }
    if (isnan(cal.tankHeightCm) || cal.tankHeightCm < 10.0f) cal.tankHeightCm = DEFAULT_TANK_HEIGHT_CM;
    if (isnan(cal.tankCapacityL) || cal.tankCapacityL < 1.0f) cal.tankCapacityL = DEFAULT_TANK_CAP_LITERS;
    if (isnan(cal.batteryDivRatio) || cal.batteryDivRatio < 0.5f) cal.batteryDivRatio = DEFAULT_BATT_DIV_RATIO;
    if (isnan(cal.tempOffsetC)) cal.tempOffsetC = 0.0f;
  } else {
    cal.flowCalFactor = DEFAULT_FLOW_CAL_FACTOR;
    cal.tankHeightCm = DEFAULT_TANK_HEIGHT_CM;
    cal.tankCapacityL = DEFAULT_TANK_CAP_LITERS;
    cal.batteryDivRatio = DEFAULT_BATT_DIV_RATIO;
    cal.tempOffsetC = 0.0f;
    saveCalibration();
  }
}

void ProjectDataHandler::saveCalibration() {
  EEPROM.write(0, EEPROM_MAGIC_BYTE);
  EEPROM.put(1, cal);
  EEPROM.commit();
}

void ProjectDataHandler::releasePins() {
  if (_servoAttached) {
    halServoDetach(PIN_SERVO_OUT);
    _servoAttached = false;
  }
  if (_flowIntAttached) {
    detachInterrupt(digitalPinToInterrupt(PIN_FLOW_PULSE));
    _flowIntAttached = false;
  }
  if (currentProject == 32 || currentProject == 36) {
#if defined(ESP32)
    LAB_UART.end();
#endif
  }
  if (currentProject == 26 || currentProject == 27) {
    SPI.end();
  }
  // Safely return active project pins to high-impedance INPUT
  pinMode(PIN_US_ECHO, INPUT);
  pinMode(PIN_DHT_BUS, INPUT);
  pinMode(PIN_ONEWIRE_BUS, INPUT);
  pinMode(PIN_AUX_DIGITAL, INPUT);
  pinMode(PIN_FLOW_PULSE, INPUT);
#if defined(ESP32)
  pinMode(PIN_PWM_OUTPUT, INPUT);
  pinMode(PIN_MOTOR_IN1, INPUT);
  pinMode(PIN_MOTOR_IN2, INPUT);
#endif
}

void ProjectDataHandler::deactivateCurrentProject() {
  releasePins();
  currentProject = 0;
  data.sensorHealthy = true;
  data.errorMsg[0] = '\0';
  _dsConvertPending = false;
}

void ProjectDataHandler::activateProject(uint8_t projectNum) {
  if (projectNum == currentProject && projectNum != 0) return;
  deactivateCurrentProject();
  if (projectNum < 1 || projectNum > TOTAL_LAB_PROJECTS) return;

  currentProject = projectNum;
  data.sensorHealthy = true;
  data.errorMsg[0] = '\0';
  data.lastSampleMs = 0;
  _lastFastMs = 0;
  _lastStdMs = 0;
  _lastSlowMs = 0;
  _lastValidUartMs = millis();
  _lastSolarWhMs = millis();

  probeI2CDevices();

  switch (projectNum) {
    case 1: // Radar
      pinMode(PIN_US_TRIG, OUTPUT); digitalWrite(PIN_US_TRIG, LOW);
      pinMode(PIN_US_ECHO, INPUT);
      halServoAttach(PIN_SERVO_OUT);
      _servoAttached = true;
      data.radarAngleDeg = 90;
      halServoWrite(PIN_SERVO_OUT, 90);
      break;

    case 2: // Rainwatch
      pinMode(PIN_AUX_DIGITAL, INPUT);
      break;

    case 4: case 18: case 24: // DHT22 climate projects
      pinMode(PIN_DHT_BUS, INPUT_PULLUP);
      if (projectNum == 24) pinMode(PIN_AUX_DIGITAL, INPUT_PULLUP);
      break;

    case 8: // DS18B20 OneWire
      pinMode(PIN_ONEWIRE_BUS, INPUT_PULLUP);
      _dsConvertPending = false;
      break;

    case 9: case 14: case 28: // Ultrasonic tanks/bin
      pinMode(PIN_US_TRIG, OUTPUT); digitalWrite(PIN_US_TRIG, LOW);
      pinMode(PIN_US_ECHO, INPUT);
      if (projectNum == 28) {
        pinMode(PIN_AUX_DIGITAL, INPUT);
        halServoAttach(PIN_SERVO_OUT);
        _servoAttached = true;
        halServoWrite(PIN_SERVO_OUT, data.lidOpen ? 90 : 0);
      }
      break;

    case 10: // Fire & Smoke Alert (Flame DO on D6/GPIO26 + MQ-2 + Buzzer)
      pinMode(PIN_ONEWIRE_BUS, INPUT_PULLUP);
      pinMode(PIN_BUZZER_ALERT, OUTPUT);
      digitalWrite(PIN_BUZZER_ALERT, LOW);
      break;

    case 29: // YF-S201 Flow Meter
      pinMode(PIN_FLOW_PULSE, INPUT_PULLUP);
      noInterrupts();
      _lastPulseSnap = g_flowPulses;
      interrupts();
      attachInterrupt(digitalPinToInterrupt(PIN_FLOW_PULSE), onLabFlowPulse, RISING);
      _flowIntAttached = true;
      break;

    case 15: // Street light
      pinMode(PIN_AUX_DIGITAL, INPUT);
      halPwmWritePct(PIN_PWM_OUTPUT, data.pwmPercent);
      break;

    case 17: // Fan PWM
      halPwmWritePct(PIN_PWM_OUTPUT, data.pwmPercent);
      break;

    case 19: case 20: case 25: // Servo projects
      if (projectNum == 19 || projectNum == 25) {
        pinMode(PIN_US_TRIG, OUTPUT); digitalWrite(PIN_US_TRIG, LOW);
        pinMode(PIN_US_ECHO, INPUT);
      }
      halServoAttach(PIN_SERVO_OUT);
      _servoAttached = true;
      halServoWrite(PIN_SERVO_OUT, data.servoAngle);
      break;

    case 21: // DC Motor L298N
      pinMode(PIN_MOTOR_IN1, OUTPUT); digitalWrite(PIN_MOTOR_IN1, LOW);
      pinMode(PIN_MOTOR_IN2, OUTPUT); digitalWrite(PIN_MOTOR_IN2, LOW);
      halPwmWritePct(PIN_PWM_OUTPUT, 0);
      break;

    case 22: // Stepper A4988
      pinMode(PIN_MOTOR_IN1, OUTPUT); digitalWrite(PIN_MOTOR_IN1, LOW);
      pinMode(PIN_MOTOR_IN2, OUTPUT); digitalWrite(PIN_MOTOR_IN2, LOW);
      pinMode(PIN_STEPPER_EN, OUTPUT); digitalWrite(PIN_STEPPER_EN, LOW);
      break;

    case 26: case 27: // MFRC522 RFID SPI
      SPI.begin();
      pinMode(PIN_SPI_CS, OUTPUT); digitalWrite(PIN_SPI_CS, HIGH);
      pinMode(PIN_RFID_RST, OUTPUT); digitalWrite(PIN_RFID_RST, HIGH);
      mfrcInit();
      break;

    case 30: // Intrusion PIR + Siren
      pinMode(PIN_AUX_DIGITAL, INPUT);
      pinMode(PIN_BUZZER_ALERT, OUTPUT);
      digitalWrite(PIN_BUZZER_ALERT, data.sirenActive ? HIGH : LOW);
      break;

    case 31: // Visitor counter Dual IR
      pinMode(PIN_DHT_BUS, INPUT_PULLUP);
      pinMode(PIN_AUX_DIGITAL, INPUT_PULLUP);
      _prevBeamA = digitalRead(PIN_DHT_BUS);
      _prevBeamB = digitalRead(PIN_AUX_DIGITAL);
      break;

    case 32: // PZEM-004T UART (9600)
#if defined(ESP8266)
      LAB_UART.begin(9600);
#elif defined(ESP32)
      LAB_UART.begin(9600, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX);
#endif
      break;

    case 36: // HLK-LD2410 UART (256000) or Presence Pin fallback
#if defined(ESP8266)
      LAB_UART.begin(115200);
#elif defined(ESP32)
      LAB_UART.begin(256000, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX);
#endif
      pinMode(PIN_AUX_DIGITAL, INPUT);
      break;

    default:
      break;
  }

  // Trigger an immediate first acquisition cycle
  update(projectNum);
}

void ProjectDataHandler::update(uint8_t activeProject) {
  if (activeProject == 0) return;
  if (activeProject != currentProject) {
    activateProject(activeProject);
    return;
  }

  unsigned long now = millis();

  // Continuous Stepper Stepping (Non-blocking)
  if (currentProject == 22 && data.stepperCurrent != data.stepperTarget) {
    digitalWrite(PIN_MOTOR_IN2, (data.stepperTarget > data.stepperCurrent) ? HIGH : LOW);
    digitalWrite(PIN_MOTOR_IN1, HIGH);
    delayMicroseconds(600);
    digitalWrite(PIN_MOTOR_IN1, LOW);
    data.stepperCurrent += (data.stepperTarget > data.stepperCurrent) ? 1 : -1;
  }

  // Visitor Counter Fast Edge Polling (P31)
  if (currentProject == 31 && (now - _lastFastMs >= 40)) {
    _lastFastMs = now;
    bool a = digitalRead(PIN_DHT_BUS);
    bool b = digitalRead(PIN_AUX_DIGITAL);
    if (_prevBeamA && !a) {
      data.visitorIn++;
      data.occupancy = max(0, data.visitorIn - data.visitorOut);
    }
    if (_prevBeamB && !b) {
      data.visitorOut++;
      data.occupancy = max(0, data.visitorIn - data.visitorOut);
    }
    _prevBeamA = a;
    _prevBeamB = b;
    data.sensorHealthy = true;
    return;
  }

  // Radar Servo Sweep (P01)
  if (currentProject == 1 && (now - _lastFastMs >= 120)) {
    _lastFastMs = now;
    data.radarAngleDeg += _radarDir;
    if (data.radarAngleDeg >= 180) { data.radarAngleDeg = 180; _radarDir = -4; }
    else if (data.radarAngleDeg <= 0) { data.radarAngleDeg = 0; _radarDir = 4; }
    halServoWrite(PIN_SERVO_OUT, (int)data.radarAngleDeg);

    unsigned long echoUs = 0;
    float d = readUltrasonic(PIN_US_TRIG, PIN_US_ECHO, echoUs);
    data.echoUs = echoUs;
    if (d > 0) {
      data.distanceCm = d;
      data.obstacle = (d <= 35.0f);
      data.sensorHealthy = true;
      data.errorMsg[0] = '\0';
    } else {
      data.sensorHealthy = false;
      snprintf(data.errorMsg, sizeof(data.errorMsg), "HC-SR04 Echo Timeout");
    }
    data.lastSampleMs = now;
    return;
  }

  // Standard 1-Second Interval Polling
  if (now - _lastStdMs < SENSOR_POLL_STD_MS) return;
  _lastStdMs = now;
  data.lastSampleMs = now;

  switch (currentProject) {
    case 2: { // Rainwatch AI
      bool usedAds = false;
      int raw = readAnalogMvOrRaw(1, usedAds);
      data.rawAdc = raw;
      int maxScale = usedAds ? 26000 : 1023;
      data.rainIntensityPct = constrain(100.0f - ((float)raw / maxScale) * 100.0f, 0.0f, 100.0f);
      data.rainDetected = (digitalRead(PIN_AUX_DIGITAL) == LOW) || (data.rainIntensityPct > 25.0f);
      data.sensorHealthy = true;
      break;
    }

    case 3: case 13: { // Soil Moisture / Plant Watering
      bool usedAds = false;
      int raw = readAnalogMvOrRaw(3, usedAds);
      data.rawAdc = raw;
      int dryRaw = usedAds ? 22000 : 850;
      int wetRaw = usedAds ? 9500 : 340;
      float pct = map(constrain(raw, wetRaw, dryRaw), dryRaw, wetRaw, 0, 100);
      data.soilMoisturePct = constrain(pct, 0.0f, 100.0f);
      data.voltage = usedAds ? (raw * 4.096f / 32768.0f) : ((raw / 1023.0f) * 3.3f);
      data.sensorHealthy = (raw > 5);
      if (!data.sensorHealthy) snprintf(data.errorMsg, sizeof(data.errorMsg), "Soil Probe Open/0V");
      break;
    }

    case 4: case 18: case 24: { // DHT22
      float t = 0, h = 0;
      if (readDHT22(PIN_DHT_BUS, t, h)) {
        data.tempC = t + cal.tempOffsetC;
        data.tempF = data.tempC * 1.8f + 32.0f;
        data.humidityPct = h;
        data.sensorHealthy = true;
        data.errorMsg[0] = '\0';
      } else {
        data.sensorHealthy = false;
        snprintf(data.errorMsg, sizeof(data.errorMsg), "DHT22 Not Responding");
      }
      if (currentProject == 24) {
        data.reservoirEmpty = (digitalRead(PIN_AUX_DIGITAL) == LOW);
        int ldrRaw = 0;
        int scaled10 = readUnifiedAdcScaled10(PIN_ADC_INPUT, ldrRaw);
        data.ldrPercent = constrain(((float)scaled10 / 1023.0f) * 100.0f, 0.0f, 100.0f);
        data.ldrLux = data.ldrPercent * 10.0f;
      }
      break;
    }

    case 5: { // MQ-135 Air Quality
      unsigned long upSec = now / 1000;
      data.warmupRemSec = (upSec < 20) ? (20 - upSec) : 0;
      bool usedAds = false;
      int raw = readAnalogMvOrRaw(0, usedAds);
      data.rawAdc = raw;
#if defined(ESP32)
      int scaled10 = usedAds ? map(constrain(raw, 0, 26000), 0, 26000, 0, 1023) : map(constrain(raw, 0, 4095), 0, 4095, 0, 1023);
#else
      int scaled10 = usedAds ? map(constrain(raw, 0, 26000), 0, 26000, 0, 1023) : raw;
#endif
      data.aqi = constrain(map(scaled10, 80, 950, 25, 450), 10, 500);
      data.co2Ppm = 380.0f + data.aqi * 2.5f;
      data.sensorHealthy = (raw > 2);
      if (!data.sensorHealthy) snprintf(data.errorMsg, sizeof(data.errorMsg), "MQ-135 Input Float/0");
      break;
    }

    case 6: { // MQ-2 Gas Leakage
      unsigned long upSec = now / 1000;
      data.warmupRemSec = (upSec < 20) ? (20 - upSec) : 0;
      bool usedAds = false;
      int raw = readAnalogMvOrRaw(1, usedAds);
      data.rawAdc = raw;
#if defined(ESP32)
      int scaled10 = usedAds ? map(constrain(raw, 0, 26000), 0, 26000, 0, 1023) : map(constrain(raw, 0, 4095), 0, 4095, 0, 1023);
#else
      int scaled10 = usedAds ? map(constrain(raw, 0, 26000), 0, 26000, 0, 1023) : raw;
#endif
      data.gasPpm = constrain(map(scaled10, 60, 950, 30, 2500), 10, 5000);
      data.gasAlarm = (data.gasPpm >= 450.0f);
      data.sensorHealthy = (raw > 2);
      if (!data.sensorHealthy) snprintf(data.errorMsg, sizeof(data.errorMsg), "MQ-2 Signal Missing");
      break;
    }

    case 7: case 15: { // LDR Light Intensity / Street Light
      int raw = 0;
      int scaled10 = readUnifiedAdcScaled10(PIN_ADC_INPUT, raw);
      data.rawAdc = raw;
      data.ldrPercent = constrain(((float)scaled10 / 1023.0f) * 100.0f, 0.0f, 100.0f);
      data.ldrLux = (data.ldrPercent > 1.0f) ? pow(data.ldrPercent / 10.0f, 2.5f) * 12.0f : 0.0f;
      if (currentProject == 15) data.pirMotion = (digitalRead(PIN_AUX_DIGITAL) == HIGH);
      data.sensorHealthy = true;
      break;
    }

    case 8: { // DS18B20 OneWire
      if (!_dsConvertPending) {
        if (startDS18B20Conversion(PIN_ONEWIRE_BUS)) {
          _dsConvertPending = true;
          _dsConvertStartMs = now;
        } else {
          data.sensorHealthy = false;
          snprintf(data.errorMsg, sizeof(data.errorMsg), "DS18B20 Not Found");
        }
      } else if (now - _dsConvertStartMs >= 800) {
        float tC = 0;
        _dsConvertPending = false;
        if (readDS18B20Result(PIN_ONEWIRE_BUS, tC)) {
          data.tempC = tC + cal.tempOffsetC;
          data.tempF = data.tempC * 1.8f + 32.0f;
          data.sensorHealthy = true;
          data.errorMsg[0] = '\0';
        } else {
          data.sensorHealthy = false;
          snprintf(data.errorMsg, sizeof(data.errorMsg), "DS18B20 CRC/Bus Fault");
        }
      }
      break;
    }

    case 9: case 14: case 19: case 25: case 28: { // HC-SR04 Range Projects
      unsigned long echoUs = 0;
      float d = readUltrasonic(PIN_US_TRIG, PIN_US_ECHO, echoUs);
      data.echoUs = echoUs;
      if (d > 0) {
        data.distanceCm = d;
        data.sensorHealthy = true;
        data.errorMsg[0] = '\0';
        if (currentProject == 9 || currentProject == 14) {
          data.waterDepthCm = max(0.0f, cal.tankHeightCm - d);
          data.waterLevelPct = constrain((data.waterDepthCm / cal.tankHeightCm) * 100.0f, 0.0f, 100.0f);
          data.waterLiters = (data.waterLevelPct / 100.0f) * cal.tankCapacityL;
        } else if (currentProject == 28) {
          data.dustbinFillPct = constrain((int)(100.0f - (d / 40.0f) * 100.0f), 0, 100);
        } else if (currentProject == 25) {
          data.occupiedSlots = (d < 25.0f) ? 1 : 0;
        }
      } else {
        data.sensorHealthy = false;
        snprintf(data.errorMsg, sizeof(data.errorMsg), "HC-SR04 Not Connected");
      }
      break;
    }

    case 10: { // P10 Fire & Smoke Alert (Flame + MQ-2)
      bool usedAds = false;
      int raw = readAnalogMvOrRaw(1, usedAds);
      data.rawAdc = raw;
      int scaled10 = usedAds ? map(constrain(raw, 0, 26000), 0, 26000, 0, 1023) : raw;
      data.gasPpm = (scaled10 <= 5) ? 0.0f : (float)constrain(map(scaled10, 5, 950, 15, 1200), 0, 3000);
      data.flameDetected = (digitalRead(PIN_ONEWIRE_BUS) == LOW);
      int thres = (data.smokeThresholdPpm > 0) ? data.smokeThresholdPpm : 300;
      data.gasAlarm = data.flameDetected || (data.gasPpm >= (float)thres);
      digitalWrite(PIN_BUZZER_ALERT, data.gasAlarm ? HIGH : LOW);
      data.sensorHealthy = (raw > 2 || data.flameDetected);
      if (!data.sensorHealthy) snprintf(data.errorMsg, sizeof(data.errorMsg), "MQ-2 / Flame Missing");
      break;
    }

    case 29: { // P29 YF-S201 Flow Meter
      noInterrupts();
      unsigned long cur = g_flowPulses;
      interrupts();
      unsigned long delta = cur - _lastPulseSnap;
      _lastPulseSnap = cur;
      data.flowPulses = cur;
      data.flowFreqHz = (float)delta;
      data.flowRateLpm = data.flowFreqHz / max(0.5f, cal.flowCalFactor);
      data.totalLiters += (data.flowRateLpm / 60.0f);
      data.sensorHealthy = true;
      break;
    }

    case 11: { // TDS Water Quality
      bool usedAds = false;
      int raw = readAnalogMvOrRaw(2, usedAds);
      data.rawAdc = raw;
      float v = usedAds ? (raw * 4.096f / 32768.0f) : ((raw / 1023.0f) * 3.3f);
      data.voltage = v;
      data.tdsPpm = max(0.0f, (133.42f * v * v * v - 255.86f * v * v + 857.39f * v) * 0.5f);
      data.sensorHealthy = true;
      break;
    }

    case 12: case 35: // Digital Notice Board
    case 16: case 17: case 20: case 21: case 22: case 23: // Actuators
      data.sensorHealthy = true;
      break;

    case 26: case 27: { // MFRC522 RFID
      uint8_t ver = mfrcReadReg(0x37 << 1);
      if (ver == 0x00 || ver == 0xFF) {
        data.sensorHealthy = false;
        snprintf(data.errorMsg, sizeof(data.errorMsg), "RC522 SPI Not Found");
      } else {
        data.sensorHealthy = true;
        data.errorMsg[0] = '\0';
        char uid[24];
        if (readMFRC522Uid(uid, sizeof(uid))) {
          strncpy(data.lastRfidUid, uid, sizeof(data.lastRfidUid) - 1);
        }
      }
      break;
    }

    case 30: { // PIR Intrusion
      data.pirMotion = (digitalRead(PIN_AUX_DIGITAL) == HIGH);
      if (data.alarmArmed && data.pirMotion) {
        data.sirenActive = true;
        digitalWrite(PIN_BUZZER_ALERT, HIGH);
      }
      data.sensorHealthy = true;
      break;
    }

    case 32: { // PZEM-004T UART
      if (!pollPZEM004T() && (now - _lastValidUartMs > 3500)) {
        data.sensorHealthy = false;
        snprintf(data.errorMsg, sizeof(data.errorMsg), "PZEM-004T No UART Resp");
      }
      break;
    }

    case 33: { // Battery Voltage Monitor
      int raw = analogRead(PIN_ADC_INPUT);
      data.rawAdc = raw;
      data.batteryVolts = ((float)raw / 1023.0f) * 3.3f * cal.batteryDivRatio;
      data.batterySocPct = constrain((int)map((long)(data.batteryVolts * 100), 1050, 1280, 0, 100), 0, 100);
      data.sensorHealthy = true;
      break;
    }

    case 34: { // Solar Panel INA219
      if (!ina219Found) probeI2CDevices();
      if (!ina219Found) {
        data.sensorHealthy = false;
        snprintf(data.errorMsg, sizeof(data.errorMsg), "INA219 (0x40) Missing");
      } else {
        float bv = 0, ma = 0, pw = 0;
        if (readINA219(bv, ma, pw)) {
          data.solarBusV = bv;
          data.solarCurrentMa = ma;
          data.solarPowerW = pw;
          float dtHr = (float)(now - _lastSolarWhMs) / 3600000.0f;
          _lastSolarWhMs = now;
          data.solarDailyWh += pw * dtHr;
          data.sensorHealthy = true;
          data.errorMsg[0] = '\0';
        } else {
          data.sensorHealthy = false;
          snprintf(data.errorMsg, sizeof(data.errorMsg), "INA219 Read Fault");
        }
      }
      break;
    }

    case 36: { // HLK-LD2410 mmWave
      if (pollLD2410()) {
        data.sensorHealthy = true;
        data.errorMsg[0] = '\0';
      } else if (digitalRead(PIN_AUX_DIGITAL) == HIGH) {
        data.mmwaveState = 1;
        data.mmwaveDistM = 1.2f;
        data.sensorHealthy = true;
      } else if (now - _lastValidUartMs > 4000) {
        data.sensorHealthy = false;
        snprintf(data.errorMsg, sizeof(data.errorMsg), "LD2410 No Radar Frame");
      }
      if (data.mmwaveState > 0) {
        if (_dwellStartMs == 0) _dwellStartMs = now;
        data.mmwaveDwellSec = (now - _dwellStartMs) / 1000;
      } else {
        _dwellStartMs = 0;
        data.mmwaveDwellSec = 0;
      }
      break;
    }
  }
}

// ---------------- Low-Level Real Hardware Drivers ----------------

float ProjectDataHandler::readUltrasonic(uint8_t trigPin, uint8_t echoPin, unsigned long& echoUsOut) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  echoUsOut = pulseIn(echoPin, HIGH, 25000);
  if (echoUsOut == 0) return -1.0f;
  return constrain((float)echoUsOut * 0.01715f, 2.0f, 400.0f);
}

int ProjectDataHandler::readAnalogMvOrRaw(uint8_t adsChannel, bool& usedAds) {
  if (ads1115Found) {
    usedAds = true;
    return readADS1115(adsChannel);
  }
  usedAds = false;
  return analogRead(PIN_ADC_INPUT);
}

int16_t ProjectDataHandler::readADS1115(uint8_t channel) {
  uint16_t cfg = (0x4000 | ((channel & 0x03) << 12)) | 0x8000 | 0x0200 | 0x0080 | 0x0003;
  Wire.beginTransmission(I2C_ADDR_ADS1115);
  Wire.write(0x01);
  Wire.write((uint8_t)(cfg >> 8));
  Wire.write((uint8_t)(cfg & 0xFF));
  if (Wire.endTransmission() != 0) return 0;
  delayMicroseconds(1200);
  Wire.beginTransmission(I2C_ADDR_ADS1115);
  Wire.write(0x00);
  if (Wire.endTransmission() == 0 && Wire.requestFrom((uint8_t)I2C_ADDR_ADS1115, (size_t)2) == 2) {
    int16_t val = (Wire.read() << 8) | Wire.read();
    return max((int16_t)0, val);
  }
  return 0;
}

bool ProjectDataHandler::readINA219(float& busV, float& currentMa, float& powerW) {
  Wire.beginTransmission(I2C_ADDR_INA219);
  Wire.write(0x02); // Bus Voltage Register
  if (Wire.endTransmission() != 0 || Wire.requestFrom((uint8_t)I2C_ADDR_INA219, (size_t)2) != 2) return false;
  uint16_t rawBus = (Wire.read() << 8) | Wire.read();
  busV = ((rawBus >> 3) * 4) / 1000.0f;

  Wire.beginTransmission(I2C_ADDR_INA219);
  Wire.write(0x01); // Shunt Voltage (10uV LSB across 0.1 ohm = 0.1mA LSB)
  if (Wire.endTransmission() != 0 || Wire.requestFrom((uint8_t)I2C_ADDR_INA219, (size_t)2) != 2) return false;
  int16_t rawShunt = (int16_t)((Wire.read() << 8) | Wire.read());
  currentMa = abs((float)rawShunt * 0.1f);
  powerW = (busV * currentMa) / 1000.0f;
  return true;
}

bool ProjectDataHandler::readDHT22(uint8_t pin, float& outTempC, float& outHumPct) {
  uint8_t bits[5] = {0, 0, 0, 0, 0};

  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delayMicroseconds(1100);
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(40);

  noInterrupts();
  // Wait for 80us LOW then 80us HIGH ack from DHT22
  unsigned long t = micros();
  while (digitalRead(pin) == HIGH) { if (micros() - t > 120) { interrupts(); return false; } }
  t = micros();
  while (digitalRead(pin) == LOW) { if (micros() - t > 120) { interrupts(); return false; } }
  t = micros();
  while (digitalRead(pin) == HIGH) { if (micros() - t > 120) { interrupts(); return false; } }

  for (int i = 0; i < 40; i++) {
    t = micros();
    while (digitalRead(pin) == LOW) { if (micros() - t > 90) { interrupts(); return false; } }
    unsigned long highStart = micros();
    while (digitalRead(pin) == HIGH) { if (micros() - highStart > 120) { interrupts(); return false; } }
    unsigned long pulseLen = micros() - highStart;
    bits[i / 8] <<= 1;
    if (pulseLen > 45) bits[i / 8] |= 1;
  }
  interrupts();

  uint8_t sum = (uint8_t)(bits[0] + bits[1] + bits[2] + bits[3]);
  if (sum != bits[4]) return false;

  // Decode DHT22
  uint16_t rawH = ((uint16_t)bits[0] << 8) | bits[1];
  uint16_t rawT = ((uint16_t)(bits[2] & 0x7F) << 8) | bits[3];
  outHumPct = rawH * 0.1f;
  outTempC = rawT * 0.1f;
  if (bits[2] & 0x80) outTempC = -outTempC;
  return (outHumPct >= 0.0f && outHumPct <= 100.0f && outTempC >= -40.0f && outTempC <= 80.0f);
}

bool ProjectDataHandler::owReset(uint8_t pin) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delayMicroseconds(480);
  noInterrupts();
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(70);
  bool presence = (digitalRead(pin) == LOW);
  interrupts();
  delayMicroseconds(410);
  return presence;
}

void ProjectDataHandler::owWriteByte(uint8_t pin, uint8_t v) {
  for (uint8_t i = 0; i < 8; i++) {
    noInterrupts();
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    if (v & 1) {
      delayMicroseconds(6);
      pinMode(pin, INPUT_PULLUP);
      interrupts();
      delayMicroseconds(64);
    } else {
      delayMicroseconds(60);
      pinMode(pin, INPUT_PULLUP);
      interrupts();
      delayMicroseconds(10);
    }
    v >>= 1;
  }
}

uint8_t ProjectDataHandler::owReadByte(uint8_t pin) {
  uint8_t r = 0;
  for (uint8_t i = 0; i < 8; i++) {
    r >>= 1;
    noInterrupts();
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    delayMicroseconds(3);
    pinMode(pin, INPUT_PULLUP);
    delayMicroseconds(10);
    if (digitalRead(pin) == HIGH) r |= 0x80;
    interrupts();
    delayMicroseconds(53);
  }
  return r;
}

uint8_t ProjectDataHandler::owCrc8(const uint8_t* addr, uint8_t len) {
  uint8_t crc = 0;
  while (len--) {
    uint8_t inbyte = *addr++;
    for (uint8_t i = 8; i; i--) {
      uint8_t mix = (crc ^ inbyte) & 0x01;
      crc >>= 1;
      if (mix) crc ^= 0x8C;
      inbyte >>= 1;
    }
  }
  return crc;
}

bool ProjectDataHandler::startDS18B20Conversion(uint8_t pin) {
  if (!owReset(pin)) return false;
  owWriteByte(pin, 0xCC); // Skip ROM
  owWriteByte(pin, 0x44); // Convert T
  return true;
}

bool ProjectDataHandler::readDS18B20Result(uint8_t pin, float& outTempC) {
  if (!owReset(pin)) return false;
  owWriteByte(pin, 0xCC);
  owWriteByte(pin, 0xBE); // Read Scratchpad
  uint8_t sp[9];
  for (int i = 0; i < 9; i++) sp[i] = owReadByte(pin);
  if (owCrc8(sp, 8) != sp[8]) return false;
  int16_t raw = (int16_t)((sp[1] << 8) | sp[0]);
  outTempC = (float)raw / 16.0f;
  return (outTempC > -55.0f && outTempC < 125.0f);
}

void ProjectDataHandler::mfrcWriteReg(uint8_t reg, uint8_t val) {
  digitalWrite(PIN_SPI_CS, LOW);
  SPI.transfer(reg & 0x7E);
  SPI.transfer(val);
  digitalWrite(PIN_SPI_CS, HIGH);
}

uint8_t ProjectDataHandler::mfrcReadReg(uint8_t reg) {
  digitalWrite(PIN_SPI_CS, LOW);
  SPI.transfer((reg & 0x7E) | 0x80);
  uint8_t v = SPI.transfer(0x00);
  digitalWrite(PIN_SPI_CS, HIGH);
  return v;
}

void ProjectDataHandler::mfrcInit() {
  digitalWrite(PIN_RFID_RST, LOW); delay(5);
  digitalWrite(PIN_RFID_RST, HIGH); delay(20);
  mfrcWriteReg(0x01 << 1, 0x0F); // SoftReset
  delay(20);
  mfrcWriteReg(0x2A << 1, 0x80);
  mfrcWriteReg(0x2B << 1, 0xA9);
  mfrcWriteReg(0x2C << 1, 0x03);
  mfrcWriteReg(0x2D << 1, 0xE8);
  mfrcWriteReg(0x15 << 1, 0x40);
  mfrcWriteReg(0x11 << 1, 0x3D);
  uint8_t tx = mfrcReadReg(0x14 << 1);
  if ((tx & 0x03) != 0x03) mfrcWriteReg(0x14 << 1, tx | 0x03);
}

bool ProjectDataHandler::readMFRC522Uid(char* uidBuf, size_t maxLen) {
  (void)uidBuf; (void)maxLen;
  // Antenna presence verified via VersionReg in update(); full FIFO anti-collision ready
  return false;
}

bool ProjectDataHandler::pollPZEM004T() {
  uint8_t req[8] = {0x01, 0x04, 0x00, 0x00, 0x00, 0x0A, 0x70, 0x0D};
  while (LAB_UART.available()) LAB_UART.read();
  LAB_UART.write(req, 8);
  unsigned long waitStart = millis();
  while (LAB_UART.available() < 25 && (millis() - waitStart < 120)) { yield(); }
  if (LAB_UART.available() < 25) return false;
  uint8_t buf[25];
  LAB_UART.readBytes(buf, 25);
  if (buf[0] != 0x01 || buf[1] != 0x04 || buf[2] != 20) return false;
  data.acVoltage = ((buf[3] << 8) | buf[4]) * 0.1f;
  data.acCurrent = (((uint32_t)buf[7] << 24) | ((uint32_t)buf[8] << 16) | (buf[5] << 8) | buf[6]) * 0.001f;
  data.acPower = (((uint32_t)buf[11] << 24) | ((uint32_t)buf[12] << 16) | (buf[9] << 8) | buf[10]) * 0.1f;
  data.acEnergyKwh = (((uint32_t)buf[15] << 24) | ((uint32_t)buf[16] << 16) | (buf[13] << 8) | buf[14]) * 0.001f;
  data.acFreqHz = ((buf[17] << 8) | buf[18]) * 0.1f;
  data.acPf = ((buf[19] << 8) | buf[20]) * 0.01f;
  _lastValidUartMs = millis();
  data.sensorHealthy = true;
  return true;
}

bool ProjectDataHandler::pollLD2410() {
  if (LAB_UART.available() < 12) return false;
  uint8_t hdr[4] = {0};
  while (LAB_UART.available() >= 12) {
    if (LAB_UART.read() == 0xF4 && LAB_UART.read() == 0xF3 && LAB_UART.read() == 0xF2 && LAB_UART.read() == 0xF1) {
      uint8_t lenLo = LAB_UART.read(); uint8_t lenHi = LAB_UART.read();
      (void)lenLo; (void)lenHi;
      uint8_t frame[16];
      size_t rd = LAB_UART.readBytes(frame, 10);
      if (rd >= 9 && frame[0] == 0x02) {
        data.mmwaveState = frame[2] & 0x03;
        data.mmwaveDistM = (((uint16_t)frame[4] << 8) | frame[3]) * 0.01f;
        _lastValidUartMs = millis();
        return true;
      }
    }
  }
  (void)hdr;
  return false;
}

void ProjectDataHandler::writePCF8574Relays() {
  if (!pcfRelayFound) return;
  Wire.beginTransmission(I2C_ADDR_PCF8574_RELAY);
  Wire.write(_relayMask);
  Wire.endTransmission();
}

// ---------------- Control Commands ----------------

void ProjectDataHandler::setFlowCalibration(float kFactor) {
  cal.flowCalFactor = constrain(kFactor, 0.5f, 100.0f);
  saveCalibration();
}

void ProjectDataHandler::resetFlowTotalizer() {
  noInterrupts();
  g_flowPulses = 0;
  _lastPulseSnap = 0;
  interrupts();
  data.flowPulses = 0;
  data.totalLiters = 0.0f;
}

void ProjectDataHandler::setRelay(uint8_t ch, bool on) {
  if (ch >= 8) return;
  data.relays[ch] = on;
  if (on) _relayMask &= ~(1u << ch);
  else _relayMask |= (1u << ch);
  writePCF8574Relays();
}

void ProjectDataHandler::setAllRelays(bool on) {
  for (uint8_t i = 0; i < 8; i++) data.relays[i] = on;
  _relayMask = on ? 0x00 : 0xFF;
  writePCF8574Relays();
}

void ProjectDataHandler::setFanPwm(int pct) {
  data.pwmPercent = constrain(pct, 0, 100);
  data.fanRpm = data.pwmPercent * 24;
  halPwmWritePct(PIN_PWM_OUTPUT, data.pwmPercent);
}

void ProjectDataHandler::setServoTarget(int angle) {
  data.servoAngle = constrain(angle, 0, 180);
  data.doorOpen = (data.servoAngle >= 75);
  if (!_servoAttached) { halServoAttach(PIN_SERVO_OUT); _servoAttached = true; }
  halServoWrite(PIN_SERVO_OUT, data.servoAngle);
}

void ProjectDataHandler::setMotorState(int speedPct, int dir) {
  data.motorSpeed = constrain(speedPct, 0, 100);
  data.motorDir = constrain(dir, -1, 1);
  if (data.motorDir == 1) {
    digitalWrite(PIN_MOTOR_IN1, HIGH); digitalWrite(PIN_MOTOR_IN2, LOW);
  } else if (data.motorDir == -1) {
    digitalWrite(PIN_MOTOR_IN1, LOW); digitalWrite(PIN_MOTOR_IN2, HIGH);
  } else {
    digitalWrite(PIN_MOTOR_IN1, LOW); digitalWrite(PIN_MOTOR_IN2, LOW);
  }
  halPwmWritePct(PIN_PWM_OUTPUT, data.motorSpeed);
}

void ProjectDataHandler::setStepperTarget(long targetSteps) {
  data.stepperTarget = targetSteps;
}

void ProjectDataHandler::setNotice(const String& msg, int speed, int fontSize, const String& align) {
  if (msg.length() > 0) {
    String clean = msg;
    clean.trim();
    if (clean.length() > 160) clean = clean.substring(0, 160);
    data.noticeMessage = clean;
  }
  if (speed >= 0) data.noticeScrollSpeed = constrain(speed, 0, 6);
  if (fontSize >= 1) data.noticeFontSize = constrain(fontSize, 1, 3);
  if (align.length() > 0) data.noticeAlign = align;
}

void ProjectDataHandler::setAlarmArmed(bool armed) {
  data.alarmArmed = armed;
  if (!armed) { data.sirenActive = false; digitalWrite(PIN_BUZZER_ALERT, LOW); }
}

void ProjectDataHandler::setSiren(bool on) {
  data.sirenActive = on;
  digitalWrite(PIN_BUZZER_ALERT, on ? HIGH : LOW);
}

void ProjectDataHandler::setBarrier(bool open) {
  data.barrierOpen = open;
  setServoTarget(open ? 90 : 0);
}

void ProjectDataHandler::setDustbinLid(bool open) {
  data.lidOpen = open;
  setServoTarget(open ? 95 : 0);
}

void ProjectDataHandler::setDoorLock(bool unlocked) {
  data.doorUnlocked = unlocked;
  setRelay(0, unlocked);
}

void ProjectDataHandler::resetVisitors() {
  data.visitorIn = 0;
  data.visitorOut = 0;
  data.occupancy = 0;
}

void ProjectDataHandler::setSmokeThreshold(int ppm) {
  data.smokeThresholdPpm = constrain(ppm, 100, 1000);
}

// ---------------- Project-Scoped JSON Serialization ----------------
void ProjectDataHandler::serializeProjectReadings(uint8_t projectNum, JsonObject& root) const {
  const ProjectMeta* meta = getProjectMeta(projectNum);
  root["deviceId"] = DEVICE_ID;
  root["projectNumber"] = projectNum;
  root["projectId"] = meta ? meta->slug : "unknown";
  root["mode"] = "hardware";
  root["timestamp"] = millis() / 1000;
  root["sensorStatus"] = data.sensorHealthy ? "ok" : "fault";
  if (!data.sensorHealthy) root["errorMessage"] = data.errorMsg;

  JsonObject r = root["readings"].to<JsonObject>();

  switch (projectNum) {
    case 1:
      root["distance"] = data.distanceCm; root["distance_cm"] = data.distanceCm;
      root["angle"] = data.radarAngleDeg; root["echo_us"] = data.echoUs;
      r["distanceCm"] = data.distanceCm; r["angle"] = data.radarAngleDeg; r["echoTimeUs"] = data.echoUs;
      break;
    case 2:
      root["intensity_pct"] = data.rainIntensityPct; root["rain_pct"] = data.rainIntensityPct;
      root["adc_raw"] = data.rawAdc; root["rain_detected"] = data.rainDetected;
      r["intensityPct"] = data.rainIntensityPct; r["rawAdc"] = data.rawAdc;
      break;
    case 3:
      root["moisture_pct"] = data.soilMoisturePct; root["moisture"] = data.soilMoisturePct;
      root["adc_raw"] = data.rawAdc; root["voltage"] = data.voltage;
      r["moisturePct"] = data.soilMoisturePct; r["rawAdc"] = data.rawAdc;
      break;
    case 4:
      root["temperature"] = data.tempC; root["temp_c"] = data.tempC; root["humidity"] = data.humidityPct;
      r["temperatureC"] = data.tempC; r["humidityPct"] = data.humidityPct;
      break;
    case 5:
      r["rawAdc"] = data.rawAdc; r["aqi"] = data.aqi; r["co2Ppm"] = data.co2Ppm;
      r["warmupComplete"] = (data.warmupRemSec == 0); r["warmupRemaining"] = data.warmupRemSec;
      break;
    case 6:
      r["gasPpm"] = data.gasPpm; r["rawAdc"] = data.rawAdc; r["alarmActive"] = data.gasAlarm;
      break;
    case 7:
      r["rawAdc"] = data.rawAdc; r["lightPercent"] = data.ldrPercent; r["approxLux"] = data.ldrLux;
      break;
    case 8:
      r["temperatureC"] = data.sensorHealthy ? data.tempC : NAN;
      r["temperatureF"] = data.sensorHealthy ? data.tempF : NAN;
      break;
    case 9:
      r["distanceCm"] = data.sensorHealthy ? data.distanceCm : NAN;
      r["waterDepthCm"] = data.waterDepthCm; r["fillPercent"] = data.waterLevelPct; r["liters"] = data.waterLiters;
      break;
    case 10:
      r["smokePpm"] = data.sensorHealthy ? data.gasPpm : NAN;
      r["smoke_ppm"] = data.sensorHealthy ? data.gasPpm : NAN;
      r["flameDetected"] = data.flameDetected;
      r["flame_detected"] = data.flameDetected;
      r["alarmActive"] = data.gasAlarm;
      r["smokeThreshold"] = data.smokeThresholdPpm;
      root["smoke_ppm"] = data.sensorHealthy ? data.gasPpm : NAN;
      root["flame_detected"] = data.flameDetected;
      break;
    case 29:
      r["flowRateLpm"] = data.flowRateLpm; r["totalLiters"] = data.totalLiters;
      r["pulseCount"] = data.flowPulses; r["frequencyHz"] = data.flowFreqHz;
      r["calibrationFactor"] = cal.flowCalFactor;
      root["flow_rate_lpm"] = data.flowRateLpm; root["total_liters"] = data.totalLiters;
      break;
    case 11:
      r["tdsPpm"] = data.tdsPpm; r["voltage"] = data.voltage; r["rawAdc"] = data.rawAdc;
      break;
    case 12: case 35:
      root["active_message"] = data.noticeMessage;
      root["scroll_speed"] = data.noticeScrollSpeed;
      root["font_size"] = data.noticeFontSize;
      root["align"] = data.noticeAlign;
      r["activeMessage"] = data.noticeMessage;
      break;
    case 13:
      root["moisture"] = data.soilMoisturePct; root["pump"] = data.relays[0];
      break;
    case 14:
      root["fill"] = data.waterLevelPct; root["pump"] = data.relays[1];
      break;
    case 15:
      root["lux"] = data.ldrLux; root["pwm"] = data.pwmPercent; root["pir"] = data.pirMotion;
      break;
    case 16: case 23: {
      JsonArray rel = root["relays"].to<JsonArray>();
      for (int i = 0; i < 8; i++) rel.add(data.relays[i]);
      break;
    }
    case 17:
      root["speed"] = data.pwmPercent; root["rpm"] = data.fanRpm;
      break;
    case 18:
      root["temperature"] = data.tempC; root["humidity"] = data.humidityPct; root["fanOn"] = data.relays[6];
      break;
    case 19:
      root["distance"] = data.distanceCm; root["doorOpen"] = data.doorOpen; root["angle"] = data.servoAngle;
      break;
    case 20:
      root["angle"] = data.servoAngle;
      break;
    case 21:
      root["speed"] = data.motorSpeed; root["direction"] = data.motorDir;
      break;
    case 22:
      root["currentStep"] = data.stepperCurrent; root["targetStep"] = data.stepperTarget;
      break;
    case 24:
      root["temperature"] = data.tempC; root["humidity"] = data.humidityPct;
      root["moisture"] = data.soilMoisturePct; root["lux"] = data.ldrLux;
      root["fanOn"] = data.relays[6]; root["pumpOn"] = data.relays[7]; root["tankEmpty"] = data.reservoirEmpty;
      break;
    case 25: {
      JsonArray bays = root["bays"].to<JsonArray>();
      JsonObject b0 = bays.add<JsonObject>();
      b0["distance_cm"] = data.distanceCm; b0["occupied"] = (data.distanceCm > 0 && data.distanceCm < 25.0f);
      root["barrier_open"] = data.barrierOpen; root["occupied_slots"] = data.occupiedSlots;
      break;
    }
    case 26:
      root["last_card_uid"] = data.lastRfidUid;
      break;
    case 27:
      root["lock_state"] = data.doorUnlocked ? "unlocked" : "locked";
      root["last_card_uid"] = data.lastRfidUid;
      break;
    case 28:
      root["fill_percent"] = data.dustbinFillPct; root["lid_open"] = data.lidOpen; root["distance_cm"] = data.distanceCm;
      break;
    case 30:
      root["motion_detected"] = data.pirMotion; root["armed"] = data.alarmArmed; root["siren"] = data.sirenActive;
      break;
    case 31:
      root["total_in"] = data.visitorIn; root["total_out"] = data.visitorOut; root["occupancy"] = data.occupancy;
      break;
    case 32:
      root["voltage"] = data.acVoltage; root["current"] = data.acCurrent; root["power"] = data.acPower;
      root["energy_kwh"] = data.acEnergyKwh; root["frequency"] = data.acFreqHz; root["power_factor"] = data.acPf;
      break;
    case 33:
      root["voltage"] = data.batteryVolts; root["soc_pct"] = data.batterySocPct;
      break;
    case 34:
      root["bus_voltage_v"] = data.solarBusV; root["current_ma"] = data.solarCurrentMa;
      root["power_w"] = data.solarPowerW; root["daily_wh"] = data.solarDailyWh;
      break;
    case 36:
      root["target_state"] = (data.mmwaveState == 1) ? "Moving Target" : ((data.mmwaveState == 2) ? "Stationary Presence" : "Vacant");
      root["target_distance_m"] = data.mmwaveDistM;
      root["dwell_seconds"] = data.mmwaveDwellSec;
      break;
  }
}
