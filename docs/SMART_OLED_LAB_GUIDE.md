# TechIoTWarriors — 36-Project Unified Smart OLED IoT Lab Guide

## 1. Complete List of All 36 Projects

| ID | Project Name | Sensor / Module | Anim / OLED Mode |
|---:|---|---|---|
| 01 | TERRASCAN X ELITE | HC-SR04 Ultrasonic + SG90 Radar Servo | Radar Sweep Arc |
| 02 | RAINWATCH AI | Resistive Rain Grid + LM393 | Falling Raindrops |
| 03 | TerraIQ | Capacitive Soil Moisture Probe v1.2 | Soil Hydration Bar |
| 04 | ATMOS AI | DHT22 / AM2302 Temp & Humidity | Thermometer + Drop |
| 05 | Smart Air Quality Monitor | MQ-135 Air Quality Gas Sensor | Air Particle Chamber |
| 06 | Gas Leakage Detector | MQ-2 Combustible Gas Sensor | Gas Plume / Alert |
| 07 | LDR Light Intensity Monitor | Photoresistor (LDR) Voltage Divider | Radiating Sun Rays |
| 08 | Digital Thermometer | DS18B20 1-Wire Precision Sensor | Mercury Thermometer |
| 09 | Water Level Monitor | HC-SR04 Overhead Tank Sonar | Wavy Tank Gauge |
| 10 | Water Flow Meter | YF-S201 Hall-Effect Flow Turbine | Pipe Stream Arrows |
| 11 | TDS Water Quality Monitor | Analog TDS Probe | Beaker Mineral Bubbles |
| **12** | **Digital Notice Board** *(Updated)* | **SSD1306 128×64 I²C OLED** | **Marquee / Aligned Notice** |
| 13 | Automatic Plant Watering | Soil Probe + Pump Relay (P0) | Soil Bar + Pump Drop |
| 14 | Smart Water Tank Controller | Ultrasonic + Inflow Relay (P1) | Wavy Tank Gauge |
| 15 | Smart Street Light | LDR + PIR + MOSFET PWM | Streetlamp Radiance |
| 16 | Wi-Fi Home Automation | 4-Channel PCF8574 Relays (P0–P3) | 4-Channel Relay Matrix |
| 17 | Fan Speed Controller | PWM MOSFET + Tachometer | Rotating Fan Rotor |
| 18 | Smart Exhaust Fan | DHT22 + Exhaust Relay (P6) | Rotating Fan Rotor |
| 19 | Automatic Door Controller | HC-SR04 + Door Servo | Door Open/Close |
| 20 | Servo Motor Web Control | SG90 / MG996R Servo | Servo Horn Protractor |
| 21 | DC Motor Control Panel | L298N H-Bridge Driver | Spinning Motor Rotor |
| 22 | Stepper Motor Controller | A4988 / DRV8825 Stepper Driver | Stepper Index Dial |
| 23 | Relay Control Dashboard | 8-Channel PCF8574 Relays (P0–P7) | 8-Channel Switch Grid |
| 24 | Smart Greenhouse Automation | DHT22 + Soil + Fan/Pump Relays | Greenhouse Status |
| 25 | Smart Parking Assistant | HC-SR04 Bay Sonar + Barrier Servo | Parking Gate Status |
| 26 | RFID Attendance System | MFRC522 13.56MHz SPI Reader | RFID Wave Rings |
| 27 | RFID Door Access | RC522 + Solenoid Lock Relay | Lock State Indicator |
| 28 | Smart Dustbin | HC-SR04 Fill + Proximity + Lid Servo | Fill + Lid Indicator |
| **29** | **Water Flow Meter** *(Updated)* | **YF-S201 Hall-Effect Flow Sensor** | **Flow Stream + K-Cal** |
| 30 | Intrusion Detection Alarm | HC-SR501 PIR + Piezo Siren | Motion Pulse Ring |
| 31 | Visitor Counter | Dual IR Break-Beams (A & B) | Occupancy Counter |
| 32 | Smart Energy Meter | PZEM-004T v3.0 UART AC Meter | AC Sine Wave |
| 33 | Battery Voltage Monitor | Precision Divider (100kΩ / 33kΩ) | Battery Cell Gauge |
| 34 | Solar Panel Monitor | INA219 High-Side I²C Power Monitor | Solar Energy Rays |
| 35 | Digital Notice Board | SSD1306 128×64 I²C OLED | Marquee / Aligned Notice |
| 36 | Smart Room Occupancy | HLK-LD2410 24GHz mmWave Radar | Expanding mmWave Arcs |

---

## 2. Project 12 & Project 29 Replacement Details

- **Project 12**: Replaced `12-vibration-tilt-monitor` with `12-digital-notice-board`.
  - Features live 128×64 SSD1306 OLED simulation preview, editable announcement text (up to 160 chars), Font Size (`1`/`2`/`3`), Scroll Speed (`0` Static / `1` Slow / `2` Normal / `4` Fast), Static Alignment (`Left`/`Center`/`Right`), Quick Presets, Dispatch History, and exclusive OLED takeover over IP.
- **Project 29**: Replaced `29-fire-smoke-alert` with `29-water-flow-meter`.
  - Features real Hall-effect interrupt metering (`L/min`, `L/hr`, `GPM`, `mL/s`), cumulative totalizer + remote reset command, pulse frequency (Hz), configurable K-factor calibration (`7.5` default, persisted to EEPROM and dashboard `localStorage`), and zero fabricated readings on missing/faulted sensors.

---

## 3. Supported ESP Boards

Verified via `arduino-cli` compilation:
1. **ESP8266**: NodeMCU 1.0 (ESP-12E / ESP-12F) — FQBN `esp8266:esp8266:nodemcuv2` (Core `3.1.2`)
2. **ESP32**: ESP32 Dev Module — FQBN `esp32:esp32:esp32` (Core `3.3.12`)

---

## 4. OLED Wiring & Pin Configuration (0.96" SSD1306 128×64 I²C)

| OLED Pin | ESP8266 NodeMCU | ESP32 DevKit | Notes |
|---|---|---|---|
| **VCC** | `3V3` | `3V3` | Do not exceed module voltage rating |
| **GND** | `GND` | `GND` | Common ground with all external supplies |
| **SCL** | `D1` (GPIO 5) | `GPIO 22` | Shared I²C Clock (100 kHz) |
| **SDA** | `D2` (GPIO 4) | `GPIO 21` | Shared I²C Data (100 kHz) |

Default I²C address: `0x3C` (firmware automatically falls back to `0x3D`).

---

## 5. Sensor & Actuator Pin Mapping (Unified Firmware `config.h`)

| Signal / Bus | ESP8266 Pin | ESP32 Pin | Used By Projects |
|---|---|---|---|
| I²C SDA / SCL | D2 (GPIO4) / D1 (GPIO5) | GPIO21 / GPIO22 | OLED (0x3C), ADS1115 (0x48), INA219 (0x40), PCF8574 (0x27) |
| Analog Input | A0 | GPIO34 (ADC1) | P02, P03, P05, P06, P07, P11, P33 (when ADS1115 absent) |
| Ultrasonic Trig / Echo | D0 (GPIO16) / D3 (GPIO0) | GPIO13 / GPIO14 | P01, P09, P14, P19, P25, P28 *(1k/2k divider on Echo!)* |
| Servo PWM | D4 (GPIO2) | GPIO25 | P01, P19, P20, P25, P28 |
| Flow Pulse Interrupt | D5 (GPIO14) | GPIO27 | P10, P29 |
| 1-Wire DS18B20 | D6 (GPIO12) | GPIO26 | P08 *(4.7kΩ pull-up to 3.3V)* |
| DHT22 Data | D7 (GPIO13) | GPIO4 | P04, P18, P24 *(4.7kΩ pull-up to 3.3V)* |
| Aux Digital (PIR/Rain/IR) | D8 (GPIO15) | GPIO32 | P02, P15, P30, P31, P36 |
| PWM Fan / LED / Motor ENA | D5 (GPIO14) | GPIO16 | P15, P17, P21 |
| Motor IN1 / IN2 (or Step/Dir) | D6 (GPIO12) / D7 (GPIO13) | GPIO17 / GPIO15 | P21, P22 |
| SPI MFRC522 (CS / RST) | D8 (GPIO15) / D3 (GPIO0) | GPIO5 / GPIO12 | P26, P27 *(3.3V ONLY!)* |
| UART PZEM / LD2410 (RX/TX) | D5 (GPIO14) / D6 (GPIO12) | GPIO16 / GPIO17 (Serial2) | P32, P36 |

**GPIO Safety:** Unified `ProjectDataHandler` dynamically releases pins when switching projects and initializes only the active project's peripherals.

---

## 6. Required Arduino Libraries

Install via Arduino IDE Library Manager:
1. `Adafruit SSD1306` (verified `2.5.17`)
2. `Adafruit GFX Library` (verified `2.0.0`)
3. `Adafruit BusIO` (verified `1.17.4`)
4. `ArduinoJson` by Benoit Blanchon (verified `7.4.3`)

Built-in core libraries (no separate install needed): `Wire`, `SPI`, `EEPROM`, `ESP8266WiFi` / `WiFi`, `ESP8266WebServer` / `WebServer`, `ESP8266mDNS` / `ESPmDNS`, `Servo` (ESP8266), `EspSoftwareSerial` (ESP8266).

---

## 7. Firmware Upload Instructions

1. Open `firmware/techiot_unified_lab/techiot_unified_lab.ino` in Arduino IDE.
2. Edit `DEFAULT_WIFI_SSID` and `DEFAULT_WIFI_PASS` in `config.h` for your 2.4 GHz Wi-Fi router or hotspot.
3. Select **NodeMCU 1.0 (ESP-12E Module)** (for ESP8266) or **ESP32 Dev Module** (for ESP32) and the correct COM port.
4. Click **Upload**.
5. Watch the 0.96" OLED:
   - Plays `TechIoTWarriors / IoT Smart Lab` boot animation.
   - Connects to Wi-Fi (or starts AP `TechIoTW_SmartLab` at `192.168.4.1`).
   - Shows `IP: <Device IP>` for 3.5 seconds, then enters `Waiting for Dashboard...`.

---

## 8. Dashboard IP Connection Instructions

1. Avoid `file://` or `https://` Mixed Content blocks by starting the zero-dependency local server from the repo folder:
   ```bash
   node lab-server.js
   ```
   Open `http://localhost:3000` in Chrome or Edge.
2. Ensure your PC and ESP are on the same Wi-Fi network (or connect PC Wi-Fi to `TechIoTW_SmartLab`, password `tech123456`, IP `192.168.4.1`).
3. Open any of the 36 project dashboards, toggle to **Hardware**, enter the IP displayed on the OLED, and click **Connect**.
4. The ESP OLED immediately switches to ONLY that project's live data and dedicated animation.
5. Opening another project dashboard and connecting switches the OLED seamlessly. Clicking **Disconnect** (or closing the tab) returns the OLED to the `TechIoTWarriors + IP` Waiting screen.

---

## 9. Troubleshooting Guide

- **`Failed to fetch` / `Mixed Content`**: Use `node lab-server.js` (`http://localhost:3000`) instead of `https://` or double-clicking `index.html` (`file://`).
- **`Connection timed out`**: Confirm PC and ESP share the same 2.4 GHz subnet (AP mode requires connecting PC to `TechIoTW_SmartLab`).
- **`Sensor Error` on OLED**: Check 3.3V/5V power, common GND, 4.7kΩ pull-ups (DHT22 / DS18B20), 1k/2k divider on HC-SR04 Echo, or I²C address (`0x40` for INA219, `0x48` for ADS1115).
- **Two tabs fighting over OLED**: Each browser tab holds a unique `clientId`. Only clicking **Connect** claims OLED control; background tabs receive `sessionConflict` and stop polling automatically.
