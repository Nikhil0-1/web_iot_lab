#ifndef UNIFIED_CONFIG_H
#define UNIFIED_CONFIG_H

#include <Arduino.h>

// =============================================================================
// TECH IOT WARRIORS — UNIFIED 36-PROJECT SMART OLED LAB CONFIGURATION
// Supports: ESP8266 (NodeMCU v2/v3) & ESP32 (DevKit)
// Display : 0.96" SSD1306 I2C OLED (128x64)
// =============================================================================

#define FIRMWARE_NAME         "TechIoTWarriors Smart OLED Lab"
#define FIRMWARE_VERSION      "4.0.0"
#define DEVICE_ID             "techiot-smart-lab-01"
#define MDNS_HOSTNAME         "techiot-lab"

#define SERIAL_BAUD_RATE      115200
#define WEB_SERVER_PORT       80

// Wi-Fi Station Credentials (Update to match your 2.4 GHz router/hotspot)
#define DEFAULT_WIFI_SSID     "xyz"
#define DEFAULT_WIFI_PASS     "22Nikhil558800"

// SoftAP Hotspot Fallback (Active if Router/Hotspot is unreachable)
#define AP_SSID               "TechIoTW_SmartLab"
#define AP_PASS               "tech123456"

// OLED Configuration
#define OLED_SCREEN_WIDTH     128
#define OLED_SCREEN_HEIGHT    64
#define OLED_RESET_PIN        -1
#define OLED_ADDR_PRIMARY     0x3C
#define OLED_ADDR_SECONDARY   0x3D

// Timeouts & Intervals (Milliseconds, Non-Blocking)
#define WIFI_CONNECT_TIMEOUT_MS   10000
#define WIFI_RECONNECT_INTERVAL   8000
#define IP_SPLASH_DURATION_MS     3500
#define DASHBOARD_TIMEOUT_MS      15000   // Return to Waiting + IP if no heartbeat/poll
#define DISCONNECT_NOTICE_MS      1800    // Show "Dashboard Disconnected" screen briefly
#define OLED_ANIM_INTERVAL_MS     90      // Smooth flicker-free ~11 FPS animation tick
#define SENSOR_POLL_FAST_MS       150
#define SENSOR_POLL_STD_MS        1000
#define SENSOR_POLL_SLOW_MS       2000

// Common I2C Addresses
#define I2C_ADDR_ADS1115          0x48
#define I2C_ADDR_INA219           0x40
#define I2C_ADDR_PCF8574_RELAY    0x27
#define I2C_ADDR_PCF8574_SELECTOR 0x20

// Calibration & EEPROM
#define EEPROM_SIZE_BYTES         128
#define EEPROM_MAGIC_BYTE         0x57    // 'W' for Warriors v4
#define DEFAULT_FLOW_CAL_FACTOR   7.5f    // YF-S201 pulses/s per L/min
#define DEFAULT_TANK_HEIGHT_CM    120.0f
#define DEFAULT_TANK_CAP_LITERS   500.0f
#define DEFAULT_BATT_DIV_RATIO    4.18f

// =============================================================================
// BOARD-SPECIFIC GPIO MAPPING (Preventing Boot & Runtime Pin Conflicts)
// =============================================================================
#if defined(ESP8266)
  #define BOARD_ARCH_NAME     "ESP8266"
  #define PIN_I2C_SDA         4    // D2
  #define PIN_I2C_SCL         5    // D1
  #define PIN_ADC_INPUT       A0   // Onboard 10-bit ADC (0-3.3V on NodeMCU)
  #define PIN_US_TRIG         16   // D0 (HC-SR04 Trigger)
  #define PIN_US_ECHO         0    // D3 (HC-SR04 Echo via 1k/2k divider)
  #define PIN_SERVO_OUT       2    // D4 (SG90/MG996R PWM)
  #define PIN_FLOW_PULSE      14   // D5 (YF-S201 Interrupt / PWM / SPI SCK / SW_RX)
  #define PIN_ONEWIRE_BUS     12   // D6 (DS18B20 / Motor IN1 / SPI MISO / SW_TX)
  #define PIN_DHT_BUS         13   // D7 (DHT22 / Motor IN2 / SPI MOSI / IR Beam A)
  #define PIN_AUX_DIGITAL     15   // D8 (PIR / Rain DO / IR Beam B / SPI CS)
  #define PIN_STEPPER_EN      16   // D0 (Active LOW when stepper active)
  #define PIN_BUZZER_ALERT    14   // D5 (Shared safely by ProjectSelector)
  #define PIN_PWM_OUTPUT      14   // D5 (1 kHz hardware PWM)
  #define PIN_MOTOR_IN1       12   // D6
  #define PIN_MOTOR_IN2       13   // D7
  #define PIN_SPI_CS          15   // D8
  #define PIN_RFID_RST        0    // D3
  #define PIN_UART_SW_RX      14   // D5
  #define PIN_UART_SW_TX      12   // D6

#elif defined(ESP32)
  #define BOARD_ARCH_NAME     "ESP32"
  #define PIN_I2C_SDA         21
  #define PIN_I2C_SCL         22
  #define PIN_ADC_INPUT       34   // ADC1_CH6 (Wi-Fi Safe)
  #define PIN_US_TRIG         13
  #define PIN_US_ECHO         14
  #define PIN_SERVO_OUT       25
  #define PIN_FLOW_PULSE      27
  #define PIN_ONEWIRE_BUS     26
  #define PIN_DHT_BUS         4
  #define PIN_AUX_DIGITAL     32
  #define PIN_AUX_DIGITAL_2   33
  #define PIN_STEPPER_EN      12
  #define PIN_BUZZER_ALERT    15
  #define PIN_PWM_OUTPUT      16
  #define PIN_MOTOR_IN1       17
  #define PIN_MOTOR_IN2       15
  #define PIN_SPI_CS          5
  #define PIN_RFID_RST        12
  #define PIN_UART_RX         16
  #define PIN_UART_TX         17

#else
  #error "Unsupported target! Select ESP8266 (NodeMCU) or ESP32 in Arduino IDE."
#endif

#endif // UNIFIED_CONFIG_H
