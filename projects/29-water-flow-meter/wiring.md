# Project 29 Wiring Guide — Water Flow Meter

## YF-S201 & OLED Wiring
- **YF-S201 Red (VCC)**: 5V / VIN
- **YF-S201 Black (GND)**: Common GND
- **YF-S201 Yellow (Signal)**: ESP8266 **D5 (GPIO14)** | ESP32 **GPIO27** (10kΩ pull-up to 3.3V)
- **OLED SCL**: ESP8266 **D1 (GPIO5)** | ESP32 **GPIO22**
- **OLED SDA**: ESP8266 **D2 (GPIO4)** | ESP32 **GPIO21**
