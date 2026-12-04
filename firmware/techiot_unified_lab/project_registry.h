#ifndef PROJECT_REGISTRY_H
#define PROJECT_REGISTRY_H

#include <Arduino.h>

#define TOTAL_LAB_PROJECTS 36

enum ProjectAnimType : uint8_t {
  ANIM_RADAR = 0,
  ANIM_RAIN,
  ANIM_SOIL,
  ANIM_CLIMATE,
  ANIM_AIR_PARTICLES,
  ANIM_GAS_PLUME,
  ANIM_SUNLIGHT,
  ANIM_THERMOMETER,
  ANIM_WATER_TANK,
  ANIM_WATER_FLOW,
  ANIM_TDS_BUBBLES,
  ANIM_NOTICE_MARQUEE,
  ANIM_PLANT_PUMP,
  ANIM_STREET_LAMP,
  ANIM_RELAY_GRID,
  ANIM_FAN_ROTOR,
  ANIM_DOOR_SLIDE,
  ANIM_SERVO_DIAL,
  ANIM_MOTOR_SPIN,
  ANIM_STEPPER_DIAL,
  ANIM_GREENHOUSE,
  ANIM_PARKING_GATE,
  ANIM_RFID_WAVES,
  ANIM_LOCK_ICON,
  ANIM_DUSTBIN_LID,
  ANIM_ALARM_BELL,
  ANIM_VISITOR_ARROWS,
  ANIM_AC_SINEWAVE,
  ANIM_BATTERY_CELLS,
  ANIM_SOLAR_PANEL,
  ANIM_MMWAVE_RINGS,
  ANIM_FIRE_FLAME
};

struct ProjectMeta {
  uint8_t id;
  const char* slug;
  const char* shortTitle;
  const char* sensorName;
  ProjectAnimType animType;
};

static const ProjectMeta PROJECT_REGISTRY[TOTAL_LAB_PROJECTS] = {
  {  1, "01-terrascan-x-elite",          "RADAR SCAN",   "HC-SR04+Servo", ANIM_RADAR },
  {  2, "02-rainwatch-ai",               "RAINWATCH AI", "Rain+LM393",    ANIM_RAIN },
  {  3, "03-terraiq",                    "TERRAIQ SOIL", "Cap Soil",      ANIM_SOIL },
  {  4, "04-atmos-ai",                   "ATMOS AI",     "DHT22",         ANIM_CLIMATE },
  {  5, "05-smart-air-quality-monitor",  "AIR QUALITY",  "MQ-135",        ANIM_AIR_PARTICLES },
  {  6, "06-gas-leakage-detector",       "GAS LEAK DET", "MQ-2",          ANIM_GAS_PLUME },
  {  7, "07-ldr-light-intensity-monitor","LIGHT LUX",    "LDR A0",        ANIM_SUNLIGHT },
  {  8, "08-digital-thermometer",        "THERMOMETER",  "DS18B20",       ANIM_THERMOMETER },
  {  9, "09-water-level-monitor",        "WATER LEVEL",  "HC-SR04",       ANIM_WATER_TANK },
  { 10, "10-fire-smoke-alert",           "FIRE & SMOKE", "Flame+MQ2",     ANIM_FIRE_FLAME },
  { 11, "11-tds-water-quality-monitor",  "TDS QUALITY",  "TDS Probe",     ANIM_TDS_BUBBLES },
  { 12, "12-digital-notice-board",       "NOTICE BOARD", "SSD1306 OLED",  ANIM_NOTICE_MARQUEE },
  { 13, "13-automatic-plant-watering",   "PLANT WATER",  "Soil+Pump",     ANIM_PLANT_PUMP },
  { 14, "14-smart-water-tank-controller","TANK CONTROL", "Sonar+Pump",    ANIM_WATER_TANK },
  { 15, "15-smart-street-light",         "STREET LIGHT", "LDR+PIR+PWM",   ANIM_STREET_LAMP },
  { 16, "16-wifi-home-automation",       "HOME RELAYS",  "4-Ch Relay",    ANIM_RELAY_GRID },
  { 17, "17-fan-speed-controller",       "FAN SPEED",    "MOSFET PWM",    ANIM_FAN_ROTOR },
  { 18, "18-smart-exhaust-fan",          "EXHAUST FAN",  "DHT22+Relay",   ANIM_FAN_ROTOR },
  { 19, "19-automatic-door-controller",  "AUTO DOOR",    "Sonar+Servo",   ANIM_DOOR_SLIDE },
  { 20, "20-servo-motor-web-control",    "SERVO ANGLE",  "SG90 Servo",    ANIM_SERVO_DIAL },
  { 21, "21-dc-motor-control-panel",     "DC MOTOR",     "L298N Bridge",  ANIM_MOTOR_SPIN },
  { 22, "22-stepper-motor-controller",   "STEPPER",      "A4988 Driver",  ANIM_STEPPER_DIAL },
  { 23, "23-relay-control-dashboard",    "8CH RELAY",    "PCF8574 8-Ch",  ANIM_RELAY_GRID },
  { 24, "24-smart-greenhouse-automation","GREENHOUSE",   "DHT+Soil+Fan",  ANIM_GREENHOUSE },
  { 25, "25-smart-parking-assistant",    "PARKING BAY",  "Sonar+Gate",    ANIM_PARKING_GATE },
  { 26, "26-rfid-attendance-system",     "RFID ATTEND",  "MFRC522 SPI",   ANIM_RFID_WAVES },
  { 27, "27-rfid-door-access",           "DOOR ACCESS",  "RC522+Lock",    ANIM_LOCK_ICON },
  { 28, "28-smart-dustbin",              "SMART BIN",    "Sonar+Servo",   ANIM_DUSTBIN_LID },
  { 29, "29-water-flow-meter",           "FLOW METER",   "YF-S201",       ANIM_WATER_FLOW },
  { 30, "30-intrusion-detection-alarm",  "INTRUSION",    "PIR+Siren",     ANIM_ALARM_BELL },
  { 31, "31-visitor-counter",            "VISITOR CNT",  "Dual IR Beam",  ANIM_VISITOR_ARROWS },
  { 32, "32-smart-energy-meter",         "ENERGY METER", "PZEM-004T",     ANIM_AC_SINEWAVE },
  { 33, "33-battery-voltage-monitor",    "BATTERY MON",  "ADC Divider",   ANIM_BATTERY_CELLS },
  { 34, "34-solar-panel-monitor",        "SOLAR PANEL",  "INA219 I2C",    ANIM_SOLAR_PANEL },
  { 35, "35-digital-notice-board",       "NOTICE BOARD", "SSD1306 OLED",  ANIM_NOTICE_MARQUEE },
  { 36, "36-smart-room-occupancy",       "OCCUPANCY",    "LD2410 mmWave", ANIM_MMWAVE_RINGS }
};

inline const ProjectMeta* getProjectMeta(uint8_t projectNum) {
  if (projectNum < 1 || projectNum > TOTAL_LAB_PROJECTS) return nullptr;
  return &PROJECT_REGISTRY[projectNum - 1];
}

inline uint8_t parseProjectIdentifier(const String& raw) {
  String s = raw;
  s.trim();
  s.toLowerCase();
  if (s.length() == 0) return 0;

  // Numeric check ("1", "01", "29", "35")
  bool allDigits = true;
  for (size_t i = 0; i < s.length(); i++) {
    if (!isDigit(s[i])) { allDigits = false; break; }
  }
  if (allDigits) {
    int n = s.toInt();
    return (n >= 1 && n <= TOTAL_LAB_PROJECTS) ? (uint8_t)n : 0;
  }

  // Exact slug or prefix match
  for (uint8_t i = 0; i < TOTAL_LAB_PROJECTS; i++) {
    String slug = String(PROJECT_REGISTRY[i].slug);
    if (s == slug) return PROJECT_REGISTRY[i].id;
    // Match short slug without "XX-" prefix (avoid ambiguous "digital-notice-board" / "water-flow-meter" matching wrong default)
    String shortSlug = slug.substring(3);
    if (s == shortSlug) return PROJECT_REGISTRY[i].id;
  }

  // Legacy short aliases from P13-P24 dashboards
  if (s == "plant-watering") return 13;
  if (s == "water-tank") return 14;
  if (s == "street-light") return 15;
  if (s == "home-automation") return 16;
  if (s == "fan-controller") return 17;
  if (s == "smart-exhaust-fan") return 18;
  if (s == "automatic-door") return 19;
  if (s == "servo-control") return 20;
  if (s == "dc-motor-control") return 21;
  if (s == "stepper-control") return 22;
  if (s == "relay-dashboard") return 23;
  if (s == "greenhouse-automation") return 24;

  // Leading "NN-"
  int dash = s.indexOf('-');
  if (dash > 0 && dash <= 2) {
    int n = s.substring(0, dash).toInt();
    if (n >= 1 && n <= TOTAL_LAB_PROJECTS) return (uint8_t)n;
  }
  return 0;
}

#endif // PROJECT_REGISTRY_H
