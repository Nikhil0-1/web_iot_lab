# Project 12 Wiring Guide — Digital Notice Board

## SSD1306 0.96" OLED I²C Connections (128×64)
- **OLED VCC**: 3.3V
- **OLED GND**: Common GND
- **OLED SCL**: ESP8266 **D1 (GPIO 5)** | ESP32 **GPIO 22**
- **OLED SDA**: ESP8266 **D2 (GPIO 4)** | ESP32 **GPIO 21**
- **I²C Address**: `0x3C` (auto-probes `0x3D` fallback)
