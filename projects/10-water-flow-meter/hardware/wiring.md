# Project 10: Water Flow Meter — Hardware Wiring Guide

## 1. Components
- **NodeMCU ESP8266** (or **ESP32 DevKit**)
- **YF-S201 Hall-Effect Flow Sensor** (1/2" inline threaded pipe fitting)
- **0.96" SSD1306 I2C OLED (128x64, `0x3C`)**

## 2. Wiring Connections

| Component / Wire | ESP8266 NodeMCU Pin | ESP32 Pin | Description |
|:---|:---|:---|:---|
| **YF-S201 Red** | **VIN (5V)** | **VIN (5V)** | Hall-effect sensor power (4.5V–18V DC) |
| **YF-S201 Black** | **GND** | **GND** | Common System Ground |
| **YF-S201 Yellow** | **D5 (GPIO14)** | **GPIO27** | Pulse signal output (use 10k pull-up to 3.3V / divider if 5V) |
| **OLED SCL** | **D1 (GPIO5)** | **GPIO22** | I2C Clock |
| **OLED SDA** | **D2 (GPIO4)** | **GPIO21** | I2C Data |

## 3. Interrupt & GPIO Notes
- Moving the pulse line to **D5 (GPIO14)** avoids conflicts with the I2C OLED bus (`D1`/`D2`).
- Pulse counting uses an `IRAM_ATTR` interrupt handler (`RISING` edge) for accurate real-time flow metering (`Q = F / K`).
