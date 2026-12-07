#include "sensor_manager.h"
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <Servo.h>
  static Servo g_radarServo;
#elif defined(ESP32)
  #include <WiFi.h>
#endif
#include <Wire.h>

extern int g_dev1SmokeThreshold;
extern uint8_t g_dev1ActiveProject;

static void halHubServoAttach(uint8_t pin) {
#if defined(ESP8266)
  g_radarServo.attach(pin, 544, 2400);
#elif defined(ESP32)
  ledcAttach(pin, 50, 14);
#endif
}

static void halHubServoWrite(uint8_t pin, int angleDeg) {
  int ang = constrain(angleDeg, 0, 180);
#if defined(ESP8266)
  (void)pin;
  g_radarServo.write(ang);
#elif defined(ESP32)
  uint32_t us = map(ang, 0, 180, 544, 2400);
  uint32_t duty = (us * 16383UL) / 20000UL;
  ledcWrite(pin, duty);
#endif
}

static float readAdcNormalized(uint8_t pin, int& outRawAvg) {
  int mn = 32767, mx = -1;
  long sum = 0;
  for (int i = 0; i < 8; i++) {
    int v = analogRead(pin);
    sum += v;
    if (v < mn) mn = v;
    if (v > mx) mx = v;
    delayMicroseconds(150);
  }
  outRawAvg = (int)((sum - mn - mx) / 6L);
  return constrain(((float)outRawAvg / ADC_MAX_COUNTS) * 100.0f, 0.0f, 100.0f);
}

// Global pulse counter (legacy)
static volatile unsigned long g_flowPulses = 0;

void IRAM_ATTR onFlowPulseInterrupt() {
  g_flowPulses++;
}

SensorManager sensorManager;

static bool readDHT22Raw(uint8_t pin, float& outTempC, float& outHumPct) {
  uint8_t bits[5] = {0, 0, 0, 0, 0};
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delayMicroseconds(1100);
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(40);

  noInterrupts();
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

  uint16_t rawH = ((uint16_t)bits[0] << 8) | bits[1];
  uint16_t rawT = ((uint16_t)(bits[2] & 0x7F) << 8) | bits[3];
  outHumPct = rawH * 0.1f;
  outTempC = rawT * 0.1f;
  if (bits[2] & 0x80) outTempC = -outTempC;
  return (outHumPct >= 0.0f && outHumPct <= 100.0f && outTempC >= -40.0f && outTempC <= 80.0f);
}

static bool owHubReset(uint8_t pin) {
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

static void owHubWriteByte(uint8_t pin, uint8_t v) {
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

static uint8_t owHubReadByte(uint8_t pin) {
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

static uint8_t owHubCrc8(const uint8_t* addr, uint8_t len) {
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

SensorManager::SensorManager()
  : _lastRadarMs(0),
    _lastAnalogMs(0),
    _lastDhtMs(0),
    _lastOneWireMs(0),
    _lastFlowMs(0),
    _lastMpuMs(0),
    _lastLevelMs(0),
    _bootTimeSec(0),
    _radarAngle(90),
    _radarDirection(2),
    _radarSweepEnabled(true),
    _lastFlowPulseCount(0),
    _ads1115Available(false),
    _mpu6050Available(false)
{
}

void SensorManager::begin() {
  _bootTimeSec = millis() / 1000;
  initPins();
  initI2C();
  initMPU6050();

  // Attach Shared Radar Servo cleanly (ESP8266 Servo / ESP32 LEDC)
  halHubServoAttach(PIN_RADAR_SERVO);
  halHubServoWrite(PIN_RADAR_SERVO, _radarAngle);

  Serial.println(F("[SENSORS] Sensor Manager initialized across all 12 projects."));
}

void SensorManager::initPins() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  pinMode(PIN_US_TRIG, OUTPUT);
  digitalWrite(PIN_US_TRIG, LOW);
  pinMode(PIN_US_ECHO, INPUT);

  pinMode(PIN_RAIN_DIGITAL, INPUT_PULLUP);
  pinMode(PIN_FLAME_DO, INPUT_PULLUP);

  pinMode(PIN_ONEWIRE_BUS, INPUT_PULLUP);
  pinMode(PIN_DHT_DATA, INPUT_PULLUP);
}

void SensorManager::initI2C() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000); // 100 kHz Standard Mode

  // Probe ADS1115
  Wire.beginTransmission(ADS1115_I2C_ADDR);
  if (Wire.endTransmission() == 0) {
    _ads1115Available = true;
    Serial.println(F("[I2C] Found ADS1115 16-Bit ADC at 0x48."));
  } else {
    _ads1115Available = false;
    Serial.println(F("[I2C] ADS1115 not detected at 0x48. Using internal ADC / fallback profile."));
  }
}

void SensorManager::initFlowInterrupt() {
  pinMode(PIN_FLOW_PULSE, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_PULSE), onFlowPulseInterrupt, RISING);
}

void SensorManager::initMPU6050() {
  Wire.beginTransmission(MPU6050_I2C_ADDR);
  if (Wire.endTransmission() == 0) {
    // Wake up MPU-6050 (write 0 to PWR_MGMT_1 register 0x6B)
    Wire.beginTransmission(MPU6050_I2C_ADDR);
    Wire.write(0x6B);
    Wire.write(0x00);
    Wire.endTransmission();
    _mpu6050Available = true;
    Serial.println(F("[I2C] Found MPU-6050 6-Axis IMU at 0x68."));
  } else {
    _mpu6050Available = false;
    Serial.println(F("[I2C] MPU-6050 not detected at 0x68."));
  }
}

void SensorManager::update() {
  unsigned long now = millis();

  // Core metadata update
  telemetryManager.data.timestampMs = now;
  telemetryManager.data.uptimeSeconds = now / 1000;
  telemetryManager.data.freeHeapBytes = ESP.getFreeHeap();
  telemetryManager.data.wifiRssi = WiFi.RSSI();

  // 1. Shared Ultrasonic Exclusivity:
  //    Project 01 (Radar) & Project 09 (Water Level) share PIN_US_TRIG / PIN_US_ECHO.
  //    Only the currently active connected project polls the ultrasonic sensor.
  if (g_dev1ActiveProject == 1) {
    if (now - _lastRadarMs >= INTERVAL_RADAR_SWEEP_MS) {
      _lastRadarMs = now;
      updateRadar();
    }
  } else if (g_dev1ActiveProject == 9) {
    if (now - _lastLevelMs >= 500) {
      _lastLevelMs = now;
      updateWaterLevel();
    }
  }

  // 2. Analog Sensors (P02, P03, P05, P06, P07, P11)
  if (now - _lastAnalogMs >= INTERVAL_ANALOG_MS) {
    _lastAnalogMs = now;
    updateAnalogSensors();
  }

  // 3. Fire & Smoke Alert (P10)
  if (now - _lastFlowMs >= 250) {
    _lastFlowMs = now;
    updateFireSmoke();
  }

  // 4. OneWire DS18B20 (P08)
  if (now - _lastOneWireMs >= INTERVAL_ONEWIRE_MS) {
    _lastOneWireMs = now;
    updateOneWire();
  }

  // 5. DHT22 Climate (P04)
  if (now - _lastDhtMs >= INTERVAL_DHT_MS) {
    _lastDhtMs = now;
    updateDHT();
  }

  // 6. Legacy IMU (optional)
  if (now - _lastMpuMs >= 200) {
    _lastMpuMs = now;
    updateMPU6050();
  }
}

// -----------------------------------------------------------------------------
// P01: TERRASCAN X ELITE (Ultrasonic Radar)
// -----------------------------------------------------------------------------
void SensorManager::updateRadar() {
  if (_radarSweepEnabled) {
    _radarAngle += _radarDirection;
    if (_radarAngle >= 180) {
      _radarAngle = 180;
      _radarDirection = -2;
    } else if (_radarAngle <= 0) {
      _radarAngle = 0;
      _radarDirection = 2;
    }
    halHubServoWrite(PIN_RADAR_SERVO, _radarAngle);
  }

  unsigned long echoUs = 0;
  float distCm = readUltrasonicCm(PIN_US_TRIG, PIN_US_ECHO, echoUs);

  telemetryManager.data.radarAngleDeg = (float)_radarAngle;
  telemetryManager.data.radarDistanceCm = distCm;
  telemetryManager.data.radarEchoUs = echoUs;
  telemetryManager.data.radarObstacle = (distCm > 0 && distCm <= 30.0f);
  telemetryManager.data.healthP01 = (distCm > 0) ? HEALTH_OK : HEALTH_DISCONNECTED;
}

// -----------------------------------------------------------------------------
// P02, P03, P05, P06, P07, P11: Analog Group
// -----------------------------------------------------------------------------
void SensorManager::updateAnalogSensors() {
  unsigned long uptime = millis() / 1000;
  int warmupLeft = (uptime < MQ_WARMUP_SECONDS) ? (MQ_WARMUP_SECONDS - uptime) : 0;

  // --- P07: LDR Photoresistor (8-Sample Trimmed Mean on ESP8266 A0 / ESP32 GPIO34) ---
  int ldrRaw = 0;
  float ldrPct = readAdcNormalized(PIN_LDR_ANALOG, ldrRaw);
  telemetryManager.data.ldrRawAdc = ldrRaw;
  telemetryManager.data.ldrPercent = ldrPct;
  // Lux approximation: calibrated power curve
  telemetryManager.data.ldrLuxEstimate = (ldrPct > 1.0f) ? (float)(pow(ldrPct / 10.0f, 2.5f) * 12.0f) : 0.0f;
  telemetryManager.data.healthP07 = HEALTH_OK;

  // If ADS1115 is present, read high-precision 16-bit channels
  int16_t adc0 = 0, adc1 = 0, adc2 = 0, adc3 = 0;
  if (_ads1115Available) {
    adc0 = readADS1115(0); // MQ-135
    adc1 = readADS1115(1); // MQ-2 / Rain
    adc2 = readADS1115(2); // TDS
    adc3 = readADS1115(3); // Soil Moisture
  }

  // --- P05: MQ-135 Air Quality ---
  telemetryManager.data.mq135WarmupSec = warmupLeft;
  if (!_ads1115Available) {
    telemetryManager.data.healthP05 = HEALTH_DISCONNECTED;
    telemetryManager.data.mq135Aqi = 0;
    telemetryManager.data.mq135Co2Ppm = 0.0f;
  } else if (warmupLeft > 0) {
    telemetryManager.data.healthP05 = HEALTH_WARMING_UP;
    telemetryManager.data.mq135Aqi = 0;
    telemetryManager.data.mq135Co2Ppm = 0.0f;
  } else {
    telemetryManager.data.healthP05 = HEALTH_OK;
    float vOut = (float)adc0 * (4.096f / 32768.0f);
    float rs = ((5.0f - vOut) * calibrationManager.cal.mq135RLoad) / max(0.05f, vOut);
    float ratio = rs / max(1.0f, calibrationManager.cal.mq135R0);
    // Atmospheric baseline: ratio ~1.0 gives AQI ~50
    int aqi = (int)(pow(ratio, -1.45f) * 55.0f);
    telemetryManager.data.mq135Aqi = constrain(aqi, 15, 500);
    telemetryManager.data.mq135Co2Ppm = constrain((float)(aqi * 8.5f + 380.0f), 400.0f, 3000.0f);
  }

  // --- P06: MQ-2 Flammable Gas ---
  if (!_ads1115Available) {
    telemetryManager.data.healthP06 = HEALTH_DISCONNECTED;
    telemetryManager.data.mq2RawAdc = 0;
    telemetryManager.data.mq2Ppm = 0.0f;
    telemetryManager.data.mq2AlarmActive = false;
  } else if (warmupLeft > 0) {
    telemetryManager.data.healthP06 = HEALTH_WARMING_UP;
    telemetryManager.data.mq2Ppm = 0.0f;
    telemetryManager.data.mq2AlarmActive = false;
  } else {
    telemetryManager.data.healthP06 = HEALTH_OK;
    telemetryManager.data.mq2RawAdc = adc1;
    float vGas = (float)adc1 * (4.096f / 32768.0f);
    float ppm = constrain(vGas * 350.0f, 10.0f, 10000.0f);
    telemetryManager.data.mq2Ppm = ppm;
    telemetryManager.data.mq2AlarmActive = (ppm >= calibrationManager.cal.mq2ThresholdPpm);
  }

  // --- P02: Rainwatch AI ---
  bool rainDig = (digitalRead(PIN_RAIN_DIGITAL) == LOW);
  telemetryManager.data.rainDetected = rainDig;
  telemetryManager.data.rainRawAdc = adc1;
  float rainPct = 0.0f;
  if (_ads1115Available) {
    rainPct = map(constrain(adc1, calibrationManager.cal.rainFloodThresholdRaw, calibrationManager.cal.rainDryThresholdRaw),
                  calibrationManager.cal.rainDryThresholdRaw, calibrationManager.cal.rainFloodThresholdRaw, 0, 100);
  } else {
    rainPct = rainDig ? 100.0f : 0.0f;
  }
  telemetryManager.data.rainIntensityPct = constrain(rainPct, 0.0f, 100.0f);
  telemetryManager.data.rainRateMmh = (rainPct > 5.0f) ? (rainPct * 0.65f) : 0.0f;
  telemetryManager.data.healthP02 = HEALTH_OK;

  // --- P03: TerraIQ Soil Moisture ---
  telemetryManager.data.soilRawAdc = adc3;
  if (!_ads1115Available) {
    telemetryManager.data.soilMoisturePct = 0.0f;
    telemetryManager.data.soilVwcPct = 0.0f;
    telemetryManager.data.healthP03 = HEALTH_DISCONNECTED;
  } else {
    float soilPct = map(constrain(adc3, calibrationManager.cal.soilWaterRaw, calibrationManager.cal.soilAirRaw),
                        calibrationManager.cal.soilAirRaw, calibrationManager.cal.soilWaterRaw, 0, 100);
    telemetryManager.data.soilMoisturePct = constrain(soilPct, 0.0f, 100.0f);
    telemetryManager.data.soilVwcPct = constrain(soilPct * 0.45f, 0.0f, 45.0f);
    telemetryManager.data.healthP03 = (adc3 > 500) ? HEALTH_OK : HEALTH_DISCONNECTED;
  }

  // --- P11: TDS Water Quality ---
  telemetryManager.data.tdsRawAdc = adc2;
  if (!_ads1115Available) {
    telemetryManager.data.tdsVoltageV = 0.0f;
    telemetryManager.data.tdsPpm = 0.0f;
    telemetryManager.data.healthP11 = HEALTH_DISCONNECTED;
  } else {
    float tdsVolt = (float)adc2 * (4.096f / 32768.0f);
    telemetryManager.data.tdsVoltageV = tdsVolt;
    float temp = (telemetryManager.data.oneWireTempC > 0) ? telemetryManager.data.oneWireTempC : 25.0f;
    float compCoeff = 1.0f + calibrationManager.cal.tdsTempCoeff * (temp - 25.0f);
    float compVolt = tdsVolt / max(0.5f, compCoeff);
    float tdsValue = (133.42f * compVolt * compVolt * compVolt - 255.86f * compVolt * compVolt + 857.39f * compVolt) * 0.5f * calibrationManager.cal.tdsKValue;
    telemetryManager.data.tdsPpm = max(0.0f, tdsValue);
    telemetryManager.data.healthP11 = HEALTH_OK;
  }
}

// -----------------------------------------------------------------------------
// P10: Fire & Smoke Alert (MQ-2 Smoke + IR Optical Flame Sensor)
// -----------------------------------------------------------------------------
void SensorManager::updateFireSmoke() {
  bool flame = (digitalRead(PIN_FLAME_DO) == LOW);
  float ppm = _ads1115Available ? telemetryManager.data.mq2Ppm : 0.0f;
  int thres = (g_dev1SmokeThreshold > 0) ? g_dev1SmokeThreshold : 300;

  telemetryManager.data.flameDetected = flame;
  telemetryManager.data.smokePpm = ppm;
  telemetryManager.data.smokeThresholdPpm = thres;
  telemetryManager.data.smokeAlarmActive = flame || (_ads1115Available && ppm >= (float)thres);

  if (flame && !_ads1115Available) {
    telemetryManager.data.healthP10 = HEALTH_OK;
  } else if (!_ads1115Available) {
    telemetryManager.data.healthP10 = HEALTH_DISCONNECTED;
  } else {
    telemetryManager.data.healthP10 = telemetryManager.data.healthP06;
  }
}

void SensorManager::updateFlowMeter() {
  // Legacy flow helper retained cleanly
}

// -----------------------------------------------------------------------------
// P08: Digital Thermometer (DS18B20 OneWire - Real 1-Wire + CRC-8)
// -----------------------------------------------------------------------------
void SensorManager::updateOneWire() {
  static bool convertPending = false;
  static unsigned long convertStartMs = 0;
  unsigned long now = millis();

  if (!convertPending) {
    if (owHubReset(PIN_ONEWIRE_BUS)) {
      owHubWriteByte(PIN_ONEWIRE_BUS, 0xCC); // Skip ROM
      owHubWriteByte(PIN_ONEWIRE_BUS, 0x44); // Convert T
      convertPending = true;
      convertStartMs = now;
    } else {
      telemetryManager.data.healthP08 = HEALTH_DISCONNECTED;
    }
  } else if (now - convertStartMs >= 800) {
    convertPending = false;
    if (owHubReset(PIN_ONEWIRE_BUS)) {
      owHubWriteByte(PIN_ONEWIRE_BUS, 0xCC);
      owHubWriteByte(PIN_ONEWIRE_BUS, 0xBE);
      uint8_t sp[9];
      for (int i = 0; i < 9; i++) sp[i] = owHubReadByte(PIN_ONEWIRE_BUS);
      int16_t raw = (int16_t)((sp[1] << 8) | sp[0]);
      static bool seenFirstValidDs = false;
      float tempC = (float)raw / 16.0f;
      if (owHubCrc8(sp, 8) == sp[8] && tempC > -55.0f && tempC < 125.0f) {
        if (raw == 0x0550 && !seenFirstValidDs) {
          seenFirstValidDs = true; // Discard DS18B20 power-on reset 85.0C phantom reading
          return;
        }
        seenFirstValidDs = true;
        telemetryManager.data.oneWireTempC = tempC + calibrationManager.cal.oneWireTempOffset;
        telemetryManager.data.oneWireTempF = (telemetryManager.data.oneWireTempC * 1.8f) + 32.0f;
        telemetryManager.data.healthP08 = HEALTH_OK;
        return;
      }
    }
    telemetryManager.data.healthP08 = HEALTH_DISCONNECTED;
  }
}

// -----------------------------------------------------------------------------
// P04: ATMOS AI (DHT22 Climate Sensor - Real Timing + Checksum)
// -----------------------------------------------------------------------------
void SensorManager::updateDHT() {
  float dhtT = 0.0f;
  float dhtH = 0.0f;

  if (readDHT22Raw(PIN_DHT_DATA, dhtT, dhtH)) {
    float finalT = dhtT + calibrationManager.cal.dhtTempOffset;
    float finalH = dhtH + calibrationManager.cal.dhtHumOffset;

    telemetryManager.data.dhtTempC = finalT;
    telemetryManager.data.dhtHumidityPct = finalH;
    telemetryManager.data.dhtHeatIndexC = calculateHeatIndex(finalT, finalH);
    telemetryManager.data.healthP04 = HEALTH_OK;
  } else {
    telemetryManager.data.healthP04 = HEALTH_DISCONNECTED;
  }
}

// -----------------------------------------------------------------------------
// P12: Vibration & Tilt (MPU-6050 + SW-420)
// -----------------------------------------------------------------------------
void SensorManager::updateMPU6050() {
  // Read SW-420 Digital Shock
  bool shock = (digitalRead(PIN_VIB_SW420) == HIGH);
  telemetryManager.data.vibTriggered = shock;

  if (_mpu6050Available) {
    Wire.beginTransmission(MPU6050_I2C_ADDR);
    Wire.write(0x3B); // Starting at ACCEL_XOUT_H
    if (Wire.endTransmission(false) == 0 && Wire.requestFrom((uint8_t)MPU6050_I2C_ADDR, (size_t)6) == 6) {
      int16_t rawAx = (Wire.read() << 8) | Wire.read();
      int16_t rawAy = (Wire.read() << 8) | Wire.read();
      int16_t rawAz = (Wire.read() << 8) | Wire.read();

      float ax = ((float)rawAx / 16384.0f) - calibrationManager.cal.accelOffsetX;
      float ay = ((float)rawAy / 16384.0f) - calibrationManager.cal.accelOffsetY;
      float az = ((float)rawAz / 16384.0f) - calibrationManager.cal.accelOffsetZ;

      float pitch = atan2(ay, sqrt(ax * ax + az * az)) * 180.0f / PI;
      float roll  = atan2(-ax, az) * 180.0f / PI;
      float totalG = sqrt(ax * ax + ay * ay + az * az);

      telemetryManager.data.tiltPitchDeg = pitch;
      telemetryManager.data.tiltRollDeg  = roll;
      telemetryManager.data.tiltTotalG   = totalG;
      telemetryManager.data.healthP12    = HEALTH_OK;
      return;
    }
  }

  // Stationary default
  telemetryManager.data.tiltPitchDeg = 0.0f;
  telemetryManager.data.tiltRollDeg  = 0.0f;
  telemetryManager.data.tiltTotalG   = 1.0f;
  telemetryManager.data.healthP12    = _mpu6050Available ? HEALTH_OK : HEALTH_DISCONNECTED;
}

// -----------------------------------------------------------------------------
// P09: Water Level Monitor (HC-SR04 Tank Headspace)
// -----------------------------------------------------------------------------
void SensorManager::updateWaterLevel() {
  unsigned long echoUs = 0;
  float emptyDistanceCm = readUltrasonicCm(PIN_US_TRIG, PIN_US_ECHO, echoUs);

  if (emptyDistanceCm > 0) {
    float tankHeight = calibrationManager.cal.tankTotalHeightCm;
    float waterDepth = max(0.0f, tankHeight - emptyDistanceCm);
    float pct = (waterDepth / tankHeight) * 100.0f;

    telemetryManager.data.waterDepthCm = waterDepth;
    telemetryManager.data.waterLevelPct = constrain(pct, 0.0f, 100.0f);
    // Cylindrical / Rectangular approximation (e.g. 500L standard tank)
    telemetryManager.data.waterVolumeLiters = (telemetryManager.data.waterLevelPct / 100.0f) * 500.0f;
    telemetryManager.data.healthP09 = HEALTH_OK;
  } else {
    telemetryManager.data.healthP09 = HEALTH_DISCONNECTED;
  }
}

// -----------------------------------------------------------------------------
// Low-Level Drivers & Math Helpers
// -----------------------------------------------------------------------------
float SensorManager::readUltrasonicCm(uint8_t trigPin, uint8_t echoPin, unsigned long& echoUs) {
  // 3-ping median filter for noisy ultrasonic reflections
  unsigned long samples[3] = {0, 0, 0};
  int validCount = 0;
  for (int i = 0; i < 3; i++) {
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);

    unsigned long us = pulseIn(echoPin, HIGH, 25000);
    if (us > 100 && us < 25000) {
      samples[validCount++] = us;
    }
    if (i < 2) delay(10);
  }
  if (validCount == 0) {
    echoUs = 0;
    return -1.0f;
  }
  if (validCount == 3) {
    if (samples[0] > samples[1]) { unsigned long t = samples[0]; samples[0] = samples[1]; samples[1] = t; }
    if (samples[1] > samples[2]) { unsigned long t = samples[1]; samples[1] = samples[2]; samples[2] = t; }
    if (samples[0] > samples[1]) { unsigned long t = samples[0]; samples[0] = samples[1]; samples[1] = t; }
    echoUs = samples[1];
  } else {
    echoUs = samples[0];
  }

  // Temperature-compensated speed of sound when valid ambient temperature is available
  float sosMps = calibrationManager.cal.speedOfSoundMps;
  if (telemetryManager.data.healthP04 == HEALTH_OK && telemetryManager.data.dhtTempC > -20.0f) {
    sosMps = 331.3f + (0.606f * telemetryManager.data.dhtTempC);
  }
  float cm = (float)echoUs * (sosMps / 20000.0f);
  return constrain(cm, calibrationManager.cal.radarMinDistCm, calibrationManager.cal.radarMaxDistCm);
}

int16_t SensorManager::readADS1115(uint8_t channel) {
  // 3-sample trimmed median on ADS1115 for noise-free 16-bit telemetry
  int16_t vals[3] = {0, 0, 0};
  for (int i = 0; i < 3; i++) {
    uint16_t muxConfig = 0x4000 | ((channel & 0x03) << 12);
    uint16_t config = muxConfig | 0x8000 | 0x0200 | 0x0080 | 0x0003;

    Wire.beginTransmission(ADS1115_I2C_ADDR);
    Wire.write(0x01); // Config register
    Wire.write((uint8_t)(config >> 8));
    Wire.write((uint8_t)(config & 0xFF));
    Wire.endTransmission();

    delayMicroseconds(1250);

    Wire.beginTransmission(ADS1115_I2C_ADDR);
    Wire.write(0x00); // Conversion register
    if (Wire.endTransmission() == 0 && Wire.requestFrom((uint8_t)ADS1115_I2C_ADDR, (size_t)2) == 2) {
      int16_t result = (Wire.read() << 8) | Wire.read();
      vals[i] = max((int16_t)0, result);
    }
  }
  if (vals[0] > vals[1]) { int16_t t = vals[0]; vals[0] = vals[1]; vals[1] = t; }
  if (vals[1] > vals[2]) { int16_t t = vals[1]; vals[1] = vals[2]; vals[2] = t; }
  if (vals[0] > vals[1]) { int16_t t = vals[0]; vals[0] = vals[1]; vals[1] = t; }
  return vals[1];
}

float SensorManager::calculateHeatIndex(float tempC, float humidityPct) {
  // NOAA Rothfusz regression equation for Heat Index
  float T = (tempC * 1.8f) + 32.0f; // Convert to F
  float R = humidityPct;
  float hiF = 0.5f * (T + 61.0f + ((T - 68.0f) * 1.2f) + (R * 0.094f));
  if (hiF >= 80.0f) {
    hiF = -42.379f + 2.04901523f * T + 10.14333127f * R
          - 0.22475541f * T * R - 0.00683783f * T * T
          - 0.05481717f * R * R + 0.00122874f * T * T * R
          + 0.00085282f * T * R * R - 0.00000199f * T * T * R * R;
  }
  return (hiF - 32.0f) / 1.8f;
}

void SensorManager::setRadarSweepEnabled(bool enabled) {
  _radarSweepEnabled = enabled;
}

void SensorManager::triggerManualRadarPing() {
  unsigned long echoUs = 0;
  float dist = readUltrasonicCm(PIN_RADAR_TRIG, PIN_RADAR_ECHO, echoUs);
  telemetryManager.data.radarDistanceCm = dist;
  telemetryManager.data.radarEchoUs = echoUs;
}

void SensorManager::resetFlowTotal() {
  noInterrupts();
  g_flowPulses = 0;
  interrupts();
  telemetryManager.data.flowTotalLiters = 0.0f;
  telemetryManager.data.flowPulseCount = 0;
}
