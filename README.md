# Smart Thermostat (ESP32)

Design with Microprocessors – lab project.

A two-board smart thermostat built on ESP32. Board A measures the temperature and lets the user set a target; board B drives the fan and the alarm. The boards talk over WiFi (TCP).

## Overview

- The temperature is measured every 10 seconds, triggered by a hardware timer interrupt.
- The user sets the target temperature with an up and a down button (0.5 °C per press, limited to 15–35 °C). Both the target and the current temperature are shown on an OLED display.
- If the temperature goes over the target, a strip of six LEDs starts blinking.
- From that moment the user has 10 seconds to press the fan button. If they do, the fan starts. If they don't, the buzzer sounds an alarm; pressing the fan button then silences the alarm and starts the fan.
- When the temperature falls below the target minus a 0.5 °C margin, the LEDs, fan and alarm all switch off.
- *(Possible extension: heating when the temperature is below the target.)*

## System architecture

| | Board A (sensor and display) | Board B (actuators) |
|---|---|---|
| Role | WiFi access point and TCP server | WiFi client |
| Does | Reads the BME280, runs the thermostat logic, shows the OLED, blinks the LEDs, reads the three buttons | Switches the fan motor and the buzzer on command |
| Sketch | `BoardA/BoardA.ino` | `BoardB/BoardB.ino` |

Board A creates the network `Thermostat`. Board B joins it and connects to `192.168.4.1`, port 80. All decisions are made on board A; board B only carries out commands.

## Hardware

| Part | Used for |
|---|---|
| ESP32 DevKit (ESP-WROOM-32) × 2 | Board A and board B |
| Multi-sensor board (BME280, I²C address 0x77) | Temperature |
| SSD1306 OLED, 128×32 (I²C address 0x3C) | Target and current temperature |
| Push buttons × 3 | Target up, target down, start fan / silence alarm |
| Strip of 6 LEDs | Over-temperature indicator |
| L298N dual H-bridge + DC motor | Fan |
| Buzzer | Alarm |

## Wiring

### Board A

| Connection | GPIO |
|---|---|
| Up button | 32 |
| Down button | 33 |
| Fan button | 27 |
| I²C SDA / SCL (BME280, OLED) | 21 / 22 |
| LED strip (6 LEDs) | 23 / 19 / 18 / 17 / 16 / 4 |

All buttons are wired between the GPIO and GND and use the internal pull-up resistors. The BME280 and the OLED share the I²C bus.

### Board B

| Connection | GPIO |
|---|---|
| L298N IN2 (fan control) | 25 |
| L298N IN1 | tied to GND (the motor only runs in one direction) |
| Buzzer | 26 |

The L298N motor supply comes from a separate source. The ground of the motor supply, the L298N and board B must be connected together.

## Communication protocol

Board A sends one character per command over TCP. Board B reads one byte at a time.

| Character | Meaning | Action on board B |
|---|---|---|
| `F` | Fan start | Motor pin high |
| `S` | Fan stop | Motor pin low |
| `A` | Alarm start | Buzzer tone at 2 kHz |
| `Q` | Alarm stop | Buzzer off |

Commands are sent when the state changes. When board B connects (or reconnects), board A immediately resends the current state, so B always catches up. If board B loses the connection, it switches the fan and buzzer off.

## Concepts used

- **Timer interrupts**: a periodic hardware timer fires every 10 s to trigger a measurement, and a second one-shot timer implements the 10 s window for the fan button. The timer interrupt only sets a flag.
- **External interrupts**: the three buttons use falling-edge interrupts with a 50 ms debounce done in the interrupt handler.
- **I²C**: the BME280 sensor and the OLED display share the bus.
- **WiFi / TCP**: board A is the access point and server, board B is the client.

## Design decisions

- **Interrupt handlers only set flags.** All I²C, display and WiFi work happens in `loop()`.
- **Hysteresis.** The over-temperature state turns on above the target and turns off only below the target minus 0.5 °C, so a reading hovering near the target does not make the LEDs, fan and alarm flicker.
- **Safeguards on link loss.** Board B switches everything off when the connection drops, and board A resends the state on reconnect, so the two boards cannot disagree for long.
- **A separate fan button.** The up and down buttons change the target, so they are not reused for the fan.

## Software setup

- Arduino IDE with the Espressif ESP32 core 3.3.12
- Libraries: Adafruit GFX, Adafruit SSD1306
- `bmx_280.h` / `bmx_280.cpp` and `i2c_utils.h` must be in the same folder as `BoardA.ino`.

## How to run

1. Upload `BoardA.ino` to board A and `BoardB.ino` to board B.
2. Power board A first. It starts the `Thermostat` network and shows the target and current temperature on the OLED.
3. Power board B. Its Serial monitor (9600 baud) prints `Connected to server` when it reaches board A.
4. Press the down button until the target is below the room temperature. The LEDs start blinking.
5. Press the fan button within 10 seconds to start the fan, or wait to hear the alarm. Pressing the fan button during the alarm silences it and starts the fan.
6. Raise the target again. The LEDs, fan and alarm switch off once the temperature is below the target minus 0.5 °C.

## Known limitations

- The system supports one client (board B) at a time.


