# Hardware notes — sensor-first bench setup

The diagram and pin table correspond to the recovered ESP32 firmware; they are **signal wiring**, not a verified power schematic. Check the exact board and breakout datasheets before wiring. The original project used an ESP32 development board, DHT22, SSD1306 I²C display, soil sensor, LDR, ultrasonic module and relay inputs.

- Turn off power before wiring. Ensure compatible grounds on non-isolated low-voltage modules and observe each module's input/supply voltage.
- GPIO 34 and 35 are input-only. Ensure their input signals stay within the ESP32's permitted voltage range; check the soil and LDR module output, especially if supplied at 5 V.
- If using a 5 V ultrasonic module such as an HC-SR04, **do not connect a 5 V ECHO output directly to GPIO 32**. Use a suitable level shifter or appropriately designed resistor divider. Verify TRIG compatibility.
- OLED I²C pull-ups must not pull SDA/SCL above the ESP32's input ratings. A bare DHT22 may need a pull-up; check the module.
- Relay signal GPIOs are active LOW in this firmware. Do not drive relay coils or loads directly from a GPIO. Use compatible rated relay modules and appropriate protected independent low-voltage load power. Start with no loads connected; leave all output flags disabled. Do not use this prototype for mains wiring.
- The full/empty tank calibration values in firmware (5 cm and 30 cm), low-water cutoff (20 cm), and fan threshold (33 °C) are historical prototype settings. Measure actual geometry and validate safe thresholds independently.
- A single instantaneous soil reading of 0 was the historical test rule, not a validated dry-soil threshold. The original sensor showed fluctuations. A safe future revision needs wet/dry calibration, filtering, hysteresis, sensor failure handling and a hard maximum pump run duration with an independent cutoff. Keep the pump disabled pending those checks.

## Suggested bench validation

1. Power the ESP32 via USB with all loads disconnected.
2. Verify each sensor's reading in the serial monitor and OLED.
3. Collect dry and wet reference readings for the installed soil sensor; confirm the direction and stability of the response.
4. Validate tank sensor distances across its working range and check failure states.
5. Inspect simulated dashboard data or export a redacted JSON test snapshot.
6. Only consider hardware actuation after independent circuit, sensor and control safety checks. The included software is not a substitute for a fail-safe controller.
