# Project 12 · Digital Notice Board

## Overview
A wireless digital announcement terminal replacing legacy Project 12, featuring a pixel-accurate 128×64 SSD1306 I²C OLED preview, text alignment (Left / Center / Right), multi-size fonts, and deterministic marquee scrolling synchronized with ESP8266/ESP32 hardware.

## Features
- Live 128×64 monochrome OLED simulation with clipping and scanline overlay.
- Editable announcement broadcaster with Font Size (6×8, 12×16, 18×24) and Scroll Speed (Static, Slow, Normal, Fast).
- Dynamic IP connection taking exclusive OLED control for Project 12 and releasing back to the default TechIoTWarriors IP screen on disconnect.
