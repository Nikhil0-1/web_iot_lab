# Device 1 — Sensors Hub production PCB

This folder contains the editable KiCad 9 project for the Device 1 sensor hub. The reference photograph was used for the user-facing layout language: grouped field connectors, a central NodeMCU carrier, a dedicated power area, status indicators, and service headers. The photograph was not used as an electrical source.

## Project files

- `KiCad_Project/Device1_Sensors_Hub.kicad_pro` — KiCad project
- `KiCad_Project/Device1_Sensors_Hub.kicad_sch` — electrical schematic
- `KiCad_Project/Device1_Sensors_Hub.kicad_pcb` — 180 mm × 120 mm, 2-layer PCB
- `Device1_Custom.pretty/` — custom terminal-block and NodeMCU carrier footprints
- `Documentation/` — schematic, PCB plot, STEP model, and DRC reports
- `Manufacturing/` — Gerbers, Excellon drill files, BOM, pick-and-place, and netlist

## Electrical architecture

The original firmware pin map contains two real resource conflicts:

1. D8/GPIO15 is shared by water-level echo, rain digital output, and SW-420.
2. ADS1115 AIN1 is shared by rain analog output and MQ-2 analog output.

The PCB resolves them with U4 and U5 (74HC4051) plus U6 (PCF8574AT, I²C address `0x20`). U6 P0/P1/P2 select the D8 source; U6 P3 selects the AIN1 analog source. D8 defaults to the level-echo channel through pulldowns so ESP8266 boot strapping remains safe.

## Assembly notes

- Use a NodeMCU v2/v3 module in the J2 carrier footprint.
- Populate the 5 V input protection, regulator, and 3.3 V LDO before fitting sensors.
- Keep MQ heater current and servo current on the 5 V rail; do not source them from the ESP8266 3.3 V output.
- Every 5 V sensor signal entering logic or ADC circuitry passes through the documented resistor conditioning network.
- The board includes an uninterrupted GND pour on B.Cu and a 5 V service pour on F.Cu with stitching vias around the core ICs.

## Verification gate

The project is electrically documented and editable, with collision-free placement and generated manufacturing outputs. The current DRC report still contains unrouted-item violations because a Freerouting engine is not installed in this environment. Before releasing to a fabricator, complete interactive/autorouted copper, then rerun DRC and ERC in KiCad and require both to be zero-error. Do not treat the generated files as a finished production release until that gate is passed.
