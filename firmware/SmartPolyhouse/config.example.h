#pragma once
// Copy to config.h locally to configure a bench setup. Never commit config.h.
// The recovered REST prototype has no production authentication/TLS design.
// Keep cloud disabled unless using an isolated, authorized test environment.
constexpr bool ENABLE_FIREBASE = false;
constexpr bool ENABLE_ACTUATORS = false;
constexpr bool ENABLE_BENCH_PUMP = false; // raw zero rule is uncalibrated; do not use unattended.
constexpr bool ENABLE_REMOTE_CONTROL = false;
const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* FIREBASE_URL = "https://YOUR_TEST_DATABASE.firebaseio.com";
