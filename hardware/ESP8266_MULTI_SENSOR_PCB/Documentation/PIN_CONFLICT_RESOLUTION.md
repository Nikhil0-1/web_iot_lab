# Device 1 pin-conflict resolution

## Source mapping reviewed

| ESP8266 resource | Original firmware uses | Product PCB handling |
|---|---|---|
| D8 / GPIO15 | Rain DO, water-level echo, SW-420 | U4 74HC4051; select one source through U6 P0–P2 |
| ADS1115 AIN1 | Rain analog, MQ-2 analog | U5 74HC4051; select one source through U6 P3 |
| D0 / GPIO16 | Radar trigger and water-level trigger | Shared trigger bus; firmware samples sequentially |
| I²C D1/D2 | ADS1115 and MPU6050 | Shared bus with U6 at `0x20` |

## Selector truth table

### U4 — D8 source

| U6 output | S2:S1:S0 | D8 source |
|---|---:|---|
| P2:P1:P0 | 000 | `LEVEL_ECHO_3V3` |
| P2:P1:P0 | 001 | `RAIN_DO_3V3` |
| P2:P1:P0 | 010 | `VIB_DO_3V3` |

### U5 — ADS1115 AIN1 source

| U6 output | S0 | AIN1 source |
|---|---:|---|
| P3 | 0 | `MQ2_AIN` |
| P3 | 1 | `RAIN_AIN` |

U5 S1 and S2 are tied low. U4/U5 unused channels are intentionally left unpopulated at the sensor input side and are marked as no-connect/NC nets in the PCB netlist.

## Firmware contract

The firmware initializes U6 after I²C startup, keeps D8 as a high-impedance input, selects the required source immediately before each read, waits for the selector settling interval, and returns to the boot-safe level channel after water-level sampling.
