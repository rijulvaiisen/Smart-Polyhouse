# 🌱 Smart Polyhouse
### Smart Agriculture Monitoring System with IoT

**ESP32 · Environmental sensing · Relay automation · Firebase prototype · Web dashboard**

A college-project prototype for observing growing conditions in a polyhouse and experimenting with automated fan, light and irrigation control. It brings embedded sensor readings and actuator status together in one dashboard to help visualize conditions and investigate control decisions.

> Prototype / portfolio project. The dashboard uses clearly labeled synthetic data by default, not current field telemetry. Hardware reliability and production cloud security have not been validated.

![ESP32 signal wiring and project architecture](docs/wiring.png)

## Explore the project

Open [dashboard/index.html](dashboard/index.html) in a desktop or mobile browser. No installation, account, internet or credentials are required. The default view includes sample sensor readings, simulated relay toggles, a water-usage chart and a crop-stress estimate. Choose **Reset demo** to restore the sample.

To inspect a local Firebase-style export, load [examples/synthetic-snapshot.json](examples/synthetic-snapshot.json) or a redacted snapshot using the file selector. Imported snapshots are read-only: relay controls are disabled. No data is uploaded or stored by the dashboard.

## What it does

| Module | Prototype implementation |
|---|---|
| Environmental sensing | DHT22 temperature and humidity, analog soil sensor, digital LDR module |
| Water level | Ultrasonic distance measurement with configurable full/empty tank distances |
| Local feedback | SSD1306 OLED and ESP32 serial monitor |
| Actuation | Active-LOW relay outputs for fan, pump and light; optional prototype dashboard override |
| Cloud integration | Original ESP32 REST interface for Firebase Realtime Database paths; off by default |
| Analytics demo | Weighted average of recent daily water usage; heuristic crop-stress indicators |
| Portfolio dashboard | Offline sample data, local JSON import, separate raw ADC and calibrated percentage |

## System architecture

[View the scalable architecture and wiring diagram](docs/wiring.svg).

**Sensors → ESP32 → local display / status → optional Firebase RTDB → dashboard data**

The firmware collects and reports readings. Prototype automation uses temperature, soil and light observations. The web dashboard illustrates the data schema with a simulation and local snapshot viewer; it no longer writes hardware commands to a live database. The original optional cloud interface is retained in the firmware for controlled bench experiments, not enabled in the packaged demo.

## Hardware and wiring

| Component | Signal | ESP32 GPIO |
|---|---|---:|
| DHT22 | DATA | 4 |
| SSD1306 I²C OLED (0x3C) | SDA / SCL | 21 / 22 |
| Soil moisture module | Analog output | 34 |
| LDR module | Digital output | 35 |
| Ultrasonic distance module | TRIG / ECHO | 26 / 32 |
| Fan relay | IN | 25 |
| Pump relay | IN | 27 |
| Light relay | IN | 33 |

[Signal wiring diagram](docs/wiring.svg) · [Wiring and calibration notes](docs/hardware.md)

## Firmware setup (bench prototype)

1. Open `firmware/SmartPolyhouse/SmartPolyhouse.ino` in Arduino IDE.
2. Install ESP32 board support and the **DHT sensor library**, **Adafruit Unified Sensor**, **Adafruit GFX Library**, **Adafruit SSD1306** libraries. WiFi, HTTPClient and Wire come from the ESP32 Arduino core.
3. Select the board matching your ESP32, then connect USB and open Serial Monitor at **115200 baud**.
4. The default configuration disables Wi-Fi/cloud, all actuator outputs, the pump, and the dashboard override. Begin with sensor-only tests. Read [hardware notes](docs/hardware.md) before connecting relays or powering any load.
5. For isolated development, the local configuration can be copied from `config.example.h` to `config.h`. The latter is ignored by Git. The Firebase REST prototype is deliberately disabled because it lacks production authentication and TLS configuration. Do not weaken database access rules to make it work.

## Engineering decisions & limitations

- The original firmware used a zero raw soil ADC reading as the pump trigger. During sensor testing, readings intermittently dropped to zero, so this is **not** a reliable irrigation threshold. The pump is gated off by default. Calibrate and filter readings and add an independent dry-run/cutoff mechanism before using real irrigation.
- Raw soil ADC values (0–4095 with the usual 12-bit ADC setting) are not moisture percentages. The dashboard displays raw ADC separately and only estimates stress when an explicitly calibrated percentage is provided.
- The water forecast is a recency-weighted average from sample/history records, not measured water savings or a trained ML model. Stress is a simple weighted rule-based indicator, not a validated agronomic prediction.
- Actual sensor calibration, field soak testing, relay driver suitability and secure authenticated cloud integration remain future work.
- Hardware connections and results require independent verification; this package does not assert crop yield, accuracy, or water-saving metrics.

## Repository map

```text
Smart-Polyhouse/
├── dashboard/                      Original visual design, offline demo
│   ├── index.html
│   └── app.js
├── firmware/SmartPolyhouse/        Recovered ESP32 prototype
│   ├── SmartPolyhouse.ino
│   └── config.example.h
├── docs/                          Wiring and data schema
├── examples/synthetic-snapshot.json
└── tests/                         Browser smoke test
```

## Verification

- Run `node tests/dashboard_smoke.js` from the repository root. The package passed tests for demo sensor values, water forecast arithmetic, relay simulation, missing-data behavior, raw/calibrated soil separation, read-only snapshot state and absence of dashboard network APIs.
- Optional browser integration test: install Python Playwright and Chromium (`pip install playwright`, `playwright install chromium`), then run `python tests/browser_smoke.py`. Full browser rendering and mobile layout were not verified in the preparation environment because an installed browser binary was unavailable.
- The actual ESP32 sketch was recovered and statically reviewed, not compiled with the ESP32 toolchain or flashed to hardware.

## Credits and status

Project: Smart Agriculture Monitoring System with IoT (Smart Polyhouse). Portfolio project documented by Rijulvaiisen B. Individual authorship of every team contribution is not asserted, and no open-source license is specified.

[GitHub profile](https://github.com/rijulvaiisen)
