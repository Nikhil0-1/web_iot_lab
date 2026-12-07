#ifndef PIN_CONFIG_H
#define PIN_CONFIG_H

#include <Arduino.h>

// =============================================================================
// DEVICE 1: SENSORS & MONITORING HUB — DUAL-BOARD PIN MAPPING (ESP8266 & ESP32)
// Shared P01 + P09 Ultrasonic Pins & Active-Project Buzzer Output
// =============================================================================

#if defined(ESP8266)
  // --- I2C BUS (Shared by SSD1306 OLED 0x3C + ADS1115 ADC 0x48) ---
  #define PIN_I2C_SCL             5   // D1 (GPIO5)
  #define PIN_I2C_SDA             4   // D2 (GPIO4)

  // --- SHARED ULTRASONIC PINS (Projects 01 TERRASCAN & 09 Water Level) ---
  // Only the currently connected dashboard triggers ultrasonic & radar servo.
  #define PIN_US_TRIG            16   // D0 (GPIO16)
  #define PIN_US_ECHO             0   // D3 (GPIO0 via 1k/2k resistor divider)
  #define PIN_RADAR_TRIG         PIN_US_TRIG
  #define PIN_RADAR_ECHO         PIN_US_ECHO
  #define PIN_RADAR_SERVO         2   // D4 (GPIO2): SG90 Servo PWM (active only in P01)
  #define PIN_LEVEL_TRIG         PIN_US_TRIG
  #define PIN_LEVEL_ECHO         PIN_US_ECHO

  // --- ACTIVE-PROJECT ALERT BUZZER (D8 Output LOW at boot, safe ESP8266 boot) ---
  #define PIN_BUZZER             15   // D8 (GPIO15): Active-HIGH piezo/transistor buzzer

  // --- DIGITAL SENSORS (Active-LOW Comparators w/ INPUT_PULLUP) ---
  #define PIN_RAIN_DIGITAL       14   // D5 (GPIO14): P02 Rain DO (shared safely w/ P10)
  #define PIN_FLAME_DO           14   // D5 (GPIO14): P10 IR Flame DO (INPUT_PULLUP)
  #define PIN_DHT_DATA           13   // D7 (GPIO13): P04 DHT22 + 4.7k pull-up
  #define PIN_ONEWIRE_BUS        12   // D6 (GPIO12): P08 DS18B20 + 4.7k pull-up
  #define PIN_LDR_ANALOG         A0   // A0 (ADC0): P07 LDR Photoresistor divider
  #define PIN_VIB_SW420          14   // Legacy alias

#elif defined(ESP32)
  // --- I2C BUS (SSD1306 OLED + ADS1115 ADC) ---
  #define PIN_I2C_SCL            22   // GPIO22
  #define PIN_I2C_SDA            21   // GPIO21

  // --- SHARED ULTRASONIC PINS (Projects 01 TERRASCAN & 09 Water Level) ---
  #define PIN_US_TRIG            13   // GPIO13
  #define PIN_US_ECHO            14   // GPIO14 (via 1k/2k divider)
  #define PIN_RADAR_TRIG         PIN_US_TRIG
  #define PIN_RADAR_ECHO         PIN_US_ECHO
  #define PIN_RADAR_SERVO        25   // GPIO25 (50Hz LEDC Servo PWM)
  #define PIN_LEVEL_TRIG         PIN_US_TRIG
  #define PIN_LEVEL_ECHO         PIN_US_ECHO

  // --- ACTIVE-PROJECT ALERT BUZZER ---
  #define PIN_BUZZER             15   // GPIO15

  // --- DIGITAL & ANALOG SENSORS (Dedicated Non-Conflicting ESP32 GPIOs) ---
  #define PIN_RAIN_DIGITAL       33   // GPIO33: P02 Rain Comparator DO
  #define PIN_FLAME_DO           27   // GPIO27: P10 IR Flame Comparator DO
  #define PIN_DHT_DATA            4   // GPIO4 : P04 DHT22 Data
  #define PIN_ONEWIRE_BUS        26   // GPIO26: P08 DS18B20 1-Wire
  #define PIN_LDR_ANALOG         34   // GPIO34 (ADC1_CH6 Wi-Fi Safe): P07 LDR
  #define PIN_VIB_SW420          27   // Legacy alias
#else
  #error "Select ESP8266 NodeMCU or ESP32 DevKit in Arduino IDE / CLI"
#endif

#define ADS_CH_MQ135            0   // ADS1115 AIN0 (P05 Air Quality)
#define ADS_CH_MQ2              1   // ADS1115 AIN1 (P06 Gas Leak / P10 Smoke / P02 Rain)
#define ADS_CH_RAIN             1   // ADS1115 AIN1
#define ADS_CH_TDS              2   // ADS1115 AIN2 (P11 TDS Water Quality)
#define ADS_CH_SOIL             3   // ADS1115 AIN3 (P03 Soil Moisture)

#define PIN_FLOW_PULSE         PIN_FLAME_DO // Legacy compatibility alias

// =============================================================================
// ELECTRICAL LEVEL SAFETY RULES:
// 1. NEVER connect 5V output of HC-SR04, MQ sensors, or Flow meter directly to
//    ESP8266 GPIO. Always use 1k/2k resistor dividers (5V * 2k / 3k = 3.3V).
// 2. Power all MQ heaters from an external 5V 2A regulator; do not pull high
//    heater current from the NodeMCU onboard 3.3V LDO.
// 3. Connect external 5V supply GND directly to NodeMCU GND (Common Ground).
// =============================================================================

#endif // PIN_CONFIG_H
