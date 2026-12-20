# Smart Thermostat (ESP32)

Design with Microprocessors – lab project.

A two-board smart thermostat built on ESP32. Board A measures the temperature and lets the user set a target; board B drives the fan and the alarm.

## Overview

- The temperature is measured every 10 seconds, triggered by a hardware timer interrupt.
- The user sets the target temperature with an up and a down button. Both the target and the current temperature are shown on an OLED display.
- If the temperature goes over the target, a LED starts blinking.
- If the user does not press a button within 10 seconds, the buzzer sounds an alarm. If they press one, the fan starts.
- *(Possible extension: heating when the temperature is below the target.)*

## Hardware

| Part | Used for |
|---|---|
| ESP32 board × 2 | Board A (sensor and display), board B (actuators) |
| Multi-sensor board (BME280) | Temperature, over I²C |
| SSD1306 OLED, 128×32 | Target and current temperature |
| Push buttons × 2 | Target up / down |
| LED | Over-temperature indicator |
| DC motor (fan) and driver | Cooling |
| Buzzer | Alarm |

## Wiring

*To be filled in once the build is final.*

| Connection | GPIO |
|---|---|
| Up button | 32 |
| Down button | 33 |
| I²C SDA / SCL (BME280, OLED) | 21 / 22 |
| LED | 4 / 16 / 17 / 18 / 19 / 23 |
| L298 - DC Motor | 25 / IN1 to GND |
| Buzzer | 26 |
