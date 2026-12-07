# Project 10: Fire & Smoke Alert — Hardware Wiring Guide

## 1. Components
- **ESP8266 NodeMCU** (or **ESP32 DevKit**)
- **MQ-2 Combustible Gas & Smoke Sensor**
- **IR Optical Flame Sensor Module**
- **Active 5V / 3.3V Buzzer**
- **0.96" SSD1306 I2C OLED (128x64, `0x3C`)**

## 2. Pin Mapping

| Signal | ESP8266 NodeMCU | ESP32 DevKit | Notes |
|:---|:---|:---|:---|
| **MQ-2 Analog (AO)** | `A0` (or ADS1115 CH1) | `GPIO34` | Voltage-divide 5V AO to <=3.3V if not using ADS1115 |
| **Flame Digital (DO)** | `D6` (`GPIO12`) | `GPIO32` | Active LOW when IR flame detected (`INPUT_PULLUP`) |
| **Alarm Buzzer (+)** | `D5` (`GPIO14`) | `GPIO15` | Active HIGH on alarm |
| **OLED SCL** | `D1` (`GPIO5`) | `GPIO22` | I2C Clock |
| **OLED SDA** | `D2` (`GPIO4`) | `GPIO21` | I2C Data |
