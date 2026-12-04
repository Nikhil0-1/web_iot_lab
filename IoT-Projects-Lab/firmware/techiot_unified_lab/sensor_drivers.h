#ifndef SENSOR_DRIVERS_H
#define SENSOR_DRIVERS_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"
#include "project_registry.h"

struct LabCalibration {
  float flowCalFactor;
  float tankHeightCm;
  float tankCapacityL;
  float batteryDivRatio;
  float tempOffsetC;
};

struct ActiveTelemetry {
  bool sensorHealthy;
  char errorMsg[48];
  unsigned long lastSampleMs;

  // Ultrasonic / Radar / Level / Parking / Dustbin
  float distanceCm;
  unsigned long echoUs;
  float radarAngleDeg;
  bool obstacle;
  float waterDepthCm;
  float waterLevelPct;
  float waterLiters;

  // Analog & Environmental
  int rawAdc;
  float voltage;
  float rainIntensityPct;
  bool rainDetected;
  float soilMoisturePct;
  int aqi;
  float co2Ppm;
  int warmupRemSec;
  float gasPpm;
  bool gasAlarm;
  bool flameDetected;
  int smokeThresholdPpm;
  float ldrPercent;
  float ldrLux;
  float tdsPpm;

  // Climate & Thermometer
  float tempC;
  float tempF;
  float humidityPct;
  float heatIndexC;

  // Flow Meter (P10 & P29)
  float flowRateLpm;
  float totalLiters;
  unsigned long flowPulses;
  float flowFreqHz;

  // Automation & Actuators (P13-P24)
  bool relays[8];
  int pwmPercent;
  int fanRpm;
  int servoAngle;
  bool doorOpen;
  int motorSpeed;
  int motorDir; // 0 stop, 1 fwd, -1 rev
  long stepperCurrent;
  long stepperTarget;
  bool pirMotion;
  bool alarmArmed;
  bool sirenActive;
  bool reservoirEmpty;

  // Smart Systems (P25-P36)
  bool barrierOpen;
  int occupiedSlots;
  bool lidOpen;
  int dustbinFillPct;
  char lastRfidUid[24];
  bool doorUnlocked;
  int visitorIn;
  int visitorOut;
  int occupancy;
  float acVoltage;
  float acCurrent;
  float acPower;
  float acEnergyKwh;
  float acFreqHz;
  float acPf;
  float batteryVolts;
  int batterySocPct;
  float solarBusV;
  float solarCurrentMa;
  float solarPowerW;
  float solarDailyWh;
  uint8_t mmwaveState; // 0 vacant, 1 moving, 2 stationary
  float mmwaveDistM;
  unsigned long mmwaveDwellSec;

  // Notice Board (P12 & P35)
  String noticeMessage;
  int noticeFontSize;
  int noticeScrollSpeed;
  String noticeAlign;
};

class ProjectDataHandler {
public:
  ProjectDataHandler();
  void begin();
  void activateProject(uint8_t projectNum);
  void deactivateCurrentProject();
  void update(uint8_t activeProject);

  // Actuator & Config Actions
  void setFlowCalibration(float kFactor);
  void resetFlowTotalizer();
  void setRelay(uint8_t ch, bool on);
  void setAllRelays(bool on);
  void setFanPwm(int pct);
  void setServoTarget(int angle);
  void setMotorState(int speedPct, int dir);
  void setStepperTarget(long targetSteps);
  void setNotice(const String& msg, int speed, int fontSize, const String& align);
  void setAlarmArmed(bool armed);
  void setSiren(bool on);
  void setBarrier(bool open);
  void setDustbinLid(bool open);
  void setDoorLock(bool unlocked);
  void resetVisitors();
  void setSmokeThreshold(int ppm);

  void serializeProjectReadings(uint8_t projectNum, JsonObject& root) const;

  ActiveTelemetry data;
  LabCalibration cal;
  uint8_t currentProject;
  bool ads1115Found;
  bool ina219Found;
  bool pcfRelayFound;
  bool mfrc522Found;

private:
  void probeI2CDevices();
  void releasePins();
  void loadCalibration();
  void saveCalibration();

  // Hardware Drivers
  float readUltrasonic(uint8_t trigPin, uint8_t echoPin, unsigned long& echoUsOut);
  int readAnalogMvOrRaw(uint8_t adsChannel, bool& usedAds);
  int16_t readADS1115(uint8_t ch);
  bool readINA219(float& busV, float& currentMa, float& powerW);
  bool readDHT22(uint8_t pin, float& outTempC, float& outHumPct);
  bool startDS18B20Conversion(uint8_t pin);
  bool readDS18B20Result(uint8_t pin, float& outTempC);
  bool readMFRC522Uid(char* uidBuf, size_t maxLen);
  bool pollPZEM004T();
  bool pollLD2410();
  void writePCF8574Relays();

  // OneWire helpers
  bool owReset(uint8_t pin);
  void owWriteByte(uint8_t pin, uint8_t v);
  uint8_t owReadByte(uint8_t pin);
  uint8_t owCrc8(const uint8_t* addr, uint8_t len);

  // SPI MFRC522 helpers
  void mfrcWriteReg(uint8_t reg, uint8_t val);
  uint8_t mfrcReadReg(uint8_t reg);
  void mfrcInit();

  unsigned long _lastFastMs;
  unsigned long _lastStdMs;
  unsigned long _lastSlowMs;
  unsigned long _lastPulseSnap;
  unsigned long _dsConvertStartMs;
  bool _dsConvertPending;
  bool _servoAttached;
  bool _flowIntAttached;
  bool _irIntsAttached;
  int _radarDir;
  uint8_t _relayMask;
  unsigned long _lastValidUartMs;
  unsigned long _lastSolarWhMs;
  unsigned long _dwellStartMs;
  bool _prevPir;
  bool _prevBeamA;
  bool _prevBeamB;
};

extern ProjectDataHandler projectHandler;

#endif // SENSOR_DRIVERS_H
