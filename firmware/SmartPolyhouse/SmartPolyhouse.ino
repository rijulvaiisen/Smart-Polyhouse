// Recovered from the ESP32 Smart Polyhouse prototype; sanitized for a private portfolio draft.
// Real relay outputs, pump and remote controls default to OFF. See README before wiring or energizing.
#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// -----------------------------------------------------
// SMART POLYHOUSE
// ESP32 + Firebase + Dashboard
// -----------------------------------------------------

// -----------------------------------------------------
// WIFI
// -----------------------------------------------------

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

// -----------------------------------------------------
// OLED
// -----------------------------------------------------

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_SDA 21
#define OLED_SCL 22

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  -1
);

// -----------------------------------------------------
// DHT22
// -----------------------------------------------------

#define DHT_PIN 4
#define DHT_TYPE DHT22

DHT dht(DHT_PIN, DHT_TYPE);

// -----------------------------------------------------
// SOIL AND LDR
// -----------------------------------------------------

#define SOIL_PIN 34
#define LDR_PIN 35

// -----------------------------------------------------
// ULTRASONIC
// -----------------------------------------------------

#define TRIG_PIN 26
#define ECHO_PIN 32

#define LOW_WATER_DISTANCE 20.0

// Tank calibration
#define TANK_FULL_DISTANCE 5.0
#define TANK_EMPTY_DISTANCE 30.0

// -----------------------------------------------------
// RELAYS
// -----------------------------------------------------

#define FAN_RELAY 25
#define PUMP_RELAY 27
#define LIGHT_RELAY 33

// Active LOW relay
#define RELAY_ON LOW
#define RELAY_OFF HIGH

// -----------------------------------------------------
// TEMPERATURE
// -----------------------------------------------------

#define FAN_TEMP 33.0

// -----------------------------------------------------
// TIMERS
// -----------------------------------------------------

unsigned long lastFirebaseUpload = 0;
unsigned long lastControlRead = 0;

const unsigned long FIREBASE_INTERVAL = 3000;
const unsigned long CONTROL_INTERVAL = 2000;

// -----------------------------------------------------
// RELAY STATES
// -----------------------------------------------------

bool fanState = false;
bool pumpState = false;
bool pumpWaterOK = false;
bool lightState = false;

// -----------------------------------------------------
// DASHBOARD CONTROL
// -----------------------------------------------------

bool dashboardFanControl = false;
bool dashboardPumpControl = false;
bool dashboardLightControl = false;

bool dashboardFanState = false;
bool dashboardPumpState = false;
bool dashboardLightState = false;

unsigned long lastDashboardCommand = 0;

const unsigned long DASHBOARD_TIMEOUT = 30000;

// -----------------------------------------------------
// WIFI CONNECTION
// -----------------------------------------------------

void connectWiFi() {
  if (!ENABLE_FIREBASE) return;

  Serial.println();
  Serial.println("Connecting to WiFi...");

  WiFi.begin(
    WIFI_SSID,
    WIFI_PASSWORD
  );

  int attempts = 0;

  while (
    WiFi.status() != WL_CONNECTED &&
    attempts < 30
  ) {

    delay(500);

    Serial.print(".");

    attempts++;
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi connected");

    Serial.print("ESP32 IP Address: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("WiFi connection FAILED");
  }
}

// -----------------------------------------------------
// FIREBASE URL
// -----------------------------------------------------

String firebasePath(String path) {

  String url = String(FIREBASE_URL);

  if (url.endsWith("/")) {
    url.remove(url.length() - 1);
  }

  return url + path + ".json";
}

// -----------------------------------------------------
// FIREBASE PUT
// -----------------------------------------------------

bool firebasePUT(
  String path,
  String json
) {

  if (!ENABLE_FIREBASE || WiFi.status() != WL_CONNECTED) {
    return false;
  }

  HTTPClient http;

  String url = firebasePath(path);

  http.begin(url);

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  int httpCode = http.PUT(json);

  String response = http.getString();

  http.end();

  if (
    httpCode >= 200 &&
    httpCode < 300
  ) {

    return true;

  } else {

    Serial.print(
      "Firebase PUT error: "
    );

    Serial.println(httpCode);

    Serial.println(response);

    return false;
  }
}

// -----------------------------------------------------
// FIREBASE GET
// -----------------------------------------------------

String firebaseGET(String path) {

  if (!ENABLE_FIREBASE || WiFi.status() != WL_CONNECTED) {
    return "";
  }

  HTTPClient http;

  String url = firebasePath(path);

  http.begin(url);

  int httpCode = http.GET();

  String response = "";

  if (
    httpCode >= 200 &&
    httpCode < 300
  ) {

    response = http.getString();
  }

  http.end();

  return response;
}

// -----------------------------------------------------
// ULTRASONIC
// -----------------------------------------------------

float getWaterDistance() {

  digitalWrite(
    TRIG_PIN,
    LOW
  );

  delayMicroseconds(2);

  digitalWrite(
    TRIG_PIN,
    HIGH
  );

  delayMicroseconds(10);

  digitalWrite(
    TRIG_PIN,
    LOW
  );

  long duration = pulseIn(
    ECHO_PIN,
    HIGH,
    30000
  );

  if (duration == 0) {

    return -1;
  }

  float distance =
    duration * 0.0343 / 2.0;

  return distance;
}

// -----------------------------------------------------
// TANK PERCENTAGE
// -----------------------------------------------------

int getTankPercent(
  float distance
) {

  if (distance < 0) {

    return -1;
  }

  float percentage =
    (
      (TANK_EMPTY_DISTANCE - distance)
      /
      (TANK_EMPTY_DISTANCE - TANK_FULL_DISTANCE)
    ) * 100.0;

  percentage = constrain(
    percentage,
    0,
    100
  );

  return (int)percentage;
}

// -----------------------------------------------------
// SET FAN
// -----------------------------------------------------

void setFan(bool state) {
  // Actuator output is disabled by default. Enable only after bench validation.
  if (!ENABLE_ACTUATORS) state = false;

  fanState = state;

  digitalWrite(
    FAN_RELAY,
    state
      ? RELAY_ON
      : RELAY_OFF
  );
}

// -----------------------------------------------------
// SET PUMP
// -----------------------------------------------------

void setPump(bool state) {
  // Actuator output is disabled by default. Enable only after bench validation.
  if (!ENABLE_ACTUATORS || !ENABLE_BENCH_PUMP || !pumpWaterOK) state = false;

  pumpState = state;

  digitalWrite(
    PUMP_RELAY,
    state
      ? RELAY_ON
      : RELAY_OFF
  );
}

// -----------------------------------------------------
// SET LIGHT
// -----------------------------------------------------

void setLight(bool state) {
  // Actuator output is disabled by default. Enable only after bench validation.
  if (!ENABLE_ACTUATORS) state = false;

  lightState = state;

  digitalWrite(
    LIGHT_RELAY,
    state
      ? RELAY_ON
      : RELAY_OFF
  );
}

// -----------------------------------------------------
// READ DASHBOARD CONTROL
// -----------------------------------------------------

void readDashboardControl() {
  if (!ENABLE_REMOTE_CONTROL) return;

  if (!ENABLE_FIREBASE || WiFi.status() != WL_CONNECTED) {
    return;
  }

  String response =
    firebaseGET("/control");

  if (
    response.length() == 0
  ) {
    return;
  }

  Serial.println();
  Serial.println(
    "Dashboard control:"
  );

  Serial.println(response);

  // ===================================================
  // FAN
  // ===================================================

  int fanIndex =
    response.indexOf("\"fan\"");

  if (fanIndex >= 0) {

    int trueIndex =
      response.indexOf(
        "true",
        fanIndex
      );

    int falseIndex =
      response.indexOf(
        "false",
        fanIndex
      );

    if (
      trueIndex >= 0 &&
      (
        falseIndex < 0 ||
        trueIndex < falseIndex
      )
    ) {

      dashboardFanControl = true;
      dashboardFanState = true;

      setFan(true);

    } else if (
      falseIndex >= 0
    ) {

      dashboardFanControl = true;
      dashboardFanState = false;

      setFan(false);
    }
  }

  // ===================================================
  // PUMP
  // ===================================================

  int pumpIndex =
    response.indexOf("\"pump\"");

  if (pumpIndex >= 0) {

    int trueIndex =
      response.indexOf(
        "true",
        pumpIndex
      );

    int falseIndex =
      response.indexOf(
        "false",
        pumpIndex
      );

    if (
      trueIndex >= 0 &&
      (
        falseIndex < 0 ||
        trueIndex < falseIndex
      )
    ) {

      dashboardPumpControl = true;
      dashboardPumpState = true;

      setPump(true);

    } else if (
      falseIndex >= 0
    ) {

      dashboardPumpControl = true;
      dashboardPumpState = false;

      setPump(false);
    }
  }

  // ===================================================
  // LIGHT
  // ===================================================

  int lightIndex =
    response.indexOf("\"light\"");

  if (lightIndex >= 0) {

    int trueIndex =
      response.indexOf(
        "true",
        lightIndex
      );

    int falseIndex =
      response.indexOf(
        "false",
        lightIndex
      );

    if (
      trueIndex >= 0 &&
      (
        falseIndex < 0 ||
        trueIndex < falseIndex
      )
    ) {

      dashboardLightControl = true;
      dashboardLightState = true;

      setLight(true);

    } else if (
      falseIndex >= 0
    ) {

      dashboardLightControl = true;
      dashboardLightState = false;

      setLight(false);
    }
  }

  lastDashboardCommand =
    millis();
}

// -----------------------------------------------------
// AUTOMATIC CONTROL
// -----------------------------------------------------

void automaticControl(
  float temperature,
  int soilValue,
  int ldrState
) {

  // ===================================================
  // FAN
  // ===================================================

  if (!dashboardFanControl) {

    if (
      !isnan(temperature) &&
      temperature >= FAN_TEMP
    ) {

      setFan(true);

      Serial.println(
        "FAN: ON"
      );

    } else {

      setFan(false);

      Serial.println(
        "FAN: OFF"
      );
    }
  }

  // ===================================================
  // PUMP
  // ===================================================
  //
  // IMPORTANT:
  //
  // This uses the RAW soil moisture value.
  //
  // soilValue == 0
  //        ↓
  //     PUMP ON
  //
  // soilValue != 0
  //        ↓
  //     PUMP OFF
  //
  // NO soil percentage is used here.
  // ===================================================

  if (!dashboardPumpControl) {

    if (soilValue == 0) {

      setPump(true);

      Serial.println(
        "PUMP: ON - Soil Value = 0"
      );

    } else {

      setPump(false);

      Serial.println(
        "PUMP: OFF - Soil Value != 0"
      );
    }
  }

  // ===================================================
  // LIGHT
  // ===================================================

  if (!dashboardLightControl) {

    if (ldrState == 1) {

      setLight(true);

      Serial.println(
        "LIGHT: ON"
      );

    } else {

      setLight(false);

      Serial.println(
        "LIGHT: OFF"
      );
    }
  }
}

// -----------------------------------------------------
// UPLOAD SENSOR DATA
// -----------------------------------------------------

void uploadSensorData(
  float temperature,
  float humidity,
  int soilValue,
  int tankPercent,
  int ldrState
) {

  String json = "{";

  // Temperature
  json += "\"temperature\":";

  if (isnan(temperature)) {
    json += "null";
  } else {
    json += String(
      temperature,
      1
    );
  }

  // Humidity
  json += ",\"humidity\":";

  if (isnan(humidity)) {
    json += "null";
  } else {
    json += String(
      humidity,
      1
    );
  }

  // ===================================================
  // RAW SOIL MOISTURE VALUE
  // ===================================================

  json += ",\"soilMoisture\":";
  json += String(soilValue);

  // Tank
  json += ",\"tankPercent\":";

  if (tankPercent < 0) {
    json += "null";
  } else {
    json += String(tankPercent);
  }

  // Light
  bool dark =
    (ldrState == 1);

  json += ",\"lightDark\":";

  json += dark
    ? "true"
    : "false";

  json += "}";

  Serial.println();
  Serial.println(
    "Uploading sensor data:"
  );

  Serial.println(json);

  firebasePUT(
    "/sensorData",
    json
  );
}

// -----------------------------------------------------
// UPLOAD RELAY STATUS
// -----------------------------------------------------

void uploadRelayStatus() {

  String json = "{";

  json += "\"fan\":";
  json += fanState
    ? "true"
    : "false";

  json += ",\"pump\":";
  json += pumpState
    ? "true"
    : "false";

  json += ",\"light\":";
  json += lightState
    ? "true"
    : "false";

  json += "}";

  firebasePUT(
    "/relayStatus",
    json
  );
}

// -----------------------------------------------------
// OLED DISPLAY
// -----------------------------------------------------

void showDisplay(
  float temperature,
  float humidity,
  int soilValue,
  int ldrState,
  int tankPercent
) {

  display.clearDisplay();

  display.setTextColor(
    SSD1306_WHITE
  );

  display.setTextSize(1);

  // ===================================================
  // TITLE
  // ===================================================

  display.setCursor(
    0,
    0
  );

  display.println(
    "SMART POLYHOUSE"
  );

  display.drawLine(
    0,
    10,
    127,
    10,
    SSD1306_WHITE
  );

  // ===================================================
  // TEMPERATURE
  // ===================================================

  display.setCursor(
    0,
    14
  );

  if (
    isnan(temperature)
  ) {

    display.println(
      "Temp: ERROR"
    );

  } else {

    display.print(
      "Temp: "
    );

    display.print(
      temperature,
      1
    );

    display.println(
      " C"
    );
  }

  // ===================================================
  // HUMIDITY
  // ===================================================

  display.setCursor(
    0,
    25
  );

  if (
    isnan(humidity)
  ) {

    display.println(
      "Humidity: ERROR"
    );

  } else {

    display.print(
      "Humidity: "
    );

    display.print(
      humidity,
      1
    );

    display.println(
      "%"
    );
  }

  // ===================================================
  // RAW SOIL VALUE
  // ===================================================

  display.setCursor(
    0,
    36
  );

  display.print(
    "Soil: "
  );

  display.print(
    soilValue
  );

  // ===================================================
  // LIGHT
  // ===================================================

  display.setCursor(
    70,
    36
  );

  if (lightState) {

    display.print(
      "L:ON"
    );

  } else {

    display.print(
      "L:OFF"
    );
  }

  // ===================================================
  // WATER
  // ===================================================

  display.setCursor(
    0,
    47
  );

  if (
    tankPercent < 0
  ) {

    display.print(
      "Tank: ERROR"
    );

  } else {

    display.print(
      "Tank: "
    );

    display.print(
      tankPercent
    );

    display.print(
      "%"
    );
  }

  // ===================================================
  // FAN
  // ===================================================

  display.setCursor(
    70,
    47
  );

  if (fanState) {

    display.print(
      "FAN:ON"
    );

  } else {

    display.print(
      "FAN:OFF"
    );
  }

  // ===================================================
  // PUMP
  // ===================================================

  display.setCursor(
    0,
    58
  );

  if (pumpState) {

    display.print(
      "PUMP:ON"
    );

  } else {

    display.print(
      "PUMP:OFF"
    );
  }

  display.display();
}

// -----------------------------------------------------
// SERIAL STATUS
// -----------------------------------------------------

void printStatus(
  float temperature,
  float humidity,
  int soilValue,
  int ldrState,
  float waterDistance,
  int tankPercent
) {

  Serial.println();
  Serial.println(
    "================================"
  );

  if (
    isnan(temperature) ||
    isnan(humidity)
  ) {

    Serial.println(
      "DHT22 ERROR"
    );

  } else {

    Serial.print(
      "Temperature: "
    );

    Serial.print(
      temperature
    );

    Serial.println(
      " C"
    );

    Serial.print(
      "Humidity: "
    );

    Serial.print(
      humidity
    );

    Serial.println(
      " %"
    );
  }

  // ===================================================
  // RAW SOIL VALUE
  // ===================================================

  Serial.print(
    "Soil Moisture Value: "
  );

  Serial.println(
    soilValue
  );

  // ===================================================
  // PUMP DECISION
  // ===================================================

  if (soilValue == 0) {

    Serial.println(
      "Pump Decision: ON"
    );

  } else {

    Serial.println(
      "Pump Decision: OFF"
    );
  }

  // ===================================================
  // LDR
  // ===================================================

  Serial.print(
    "LDR Status: "
  );

  Serial.println(
    ldrState
  );

  // ===================================================
  // WATER
  // ===================================================

  if (
    waterDistance < 0
  ) {

    Serial.println(
      "Water Level: SENSOR ERROR"
    );

  } else {

    Serial.print(
      "Water Distance: "
    );

    Serial.print(
      waterDistance
    );

    Serial.println(
      " cm"
    );

    if (
      waterDistance >=
      LOW_WATER_DISTANCE
    ) {

      Serial.println(
        "Water Level: LOW"
      );

    } else {

      Serial.println(
        "Water Level: OK"
      );
    }
  }

  // ===================================================
  // RELAYS
  // ===================================================

  Serial.print(
    "Fan: "
  );

  Serial.println(
    fanState
      ? "ON"
      : "OFF"
  );

  Serial.print(
    "Pump: "
  );

  Serial.println(
    pumpState
      ? "ON"
      : "OFF"
  );

  Serial.print(
    "Light: "
  );

  Serial.println(
    lightState
      ? "ON"
      : "OFF"
  );

  Serial.println(
    "================================"
  );
}

// -----------------------------------------------------
// SETUP
// -----------------------------------------------------

void setup() {
  // Safe default levels before sensor initialization.
  const int relayPins[] = {FAN_RELAY, PUMP_RELAY, LIGHT_RELAY};
  for (int pin : relayPins) {
    digitalWrite(pin, RELAY_OFF); pinMode(pin, OUTPUT);
  }

  Serial.begin(
    115200
  );

  // ===================================================
  // DHT
  // ===================================================

  dht.begin();

  // ===================================================
  // OLED
  // ===================================================

  Wire.begin(
    OLED_SDA,
    OLED_SCL
  );

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED NOT FOUND; outputs remain off.");
    pinMode(FAN_RELAY, OUTPUT); digitalWrite(FAN_RELAY, RELAY_OFF);
    pinMode(PUMP_RELAY, OUTPUT); digitalWrite(PUMP_RELAY, RELAY_OFF);
    pinMode(LIGHT_RELAY, OUTPUT); digitalWrite(LIGHT_RELAY, RELAY_OFF);
    while (true) delay(1000);
  }

  // ===================================================
  // SENSOR PINS
  // ===================================================

  pinMode(
    SOIL_PIN,
    INPUT
  );

  pinMode(
    LDR_PIN,
    INPUT
  );

  // ===================================================
  // ULTRASONIC
  // ===================================================

  pinMode(
    TRIG_PIN,
    OUTPUT
  );

  pinMode(
    ECHO_PIN,
    INPUT
  );

  // ===================================================
  // RELAYS
  // ===================================================

  pinMode(
    FAN_RELAY,
    OUTPUT
  );

  pinMode(
    PUMP_RELAY,
    OUTPUT
  );

  pinMode(
    LIGHT_RELAY,
    OUTPUT
  );

  // ===================================================
  // ALL RELAYS OFF AT START
  // ===================================================

  setFan(false);
  setPump(false);
  setLight(false);

  // ===================================================
  // OLED START SCREEN
  // ===================================================

  display.clearDisplay();

  display.setTextColor(
    SSD1306_WHITE
  );

  display.setTextSize(1);

  display.setCursor(
    5,
    5
  );

  display.println(
    "SMART"
  );

  display.setCursor(
    5,
    20
  );

  display.println(
    "POLYHOUSE"
  );

  display.setCursor(
    5,
    35
  );

  display.println(
    "CULTIVATION"
  );

  display.setCursor(
    5,
    52
  );

  display.println(
    "CONNECTING..."
  );

  display.display();

  delay(1000);

  // ===================================================
  // WIFI
  // ===================================================

  connectWiFi();

  delay(1500);

  Serial.println();
  Serial.println(
    "================================"
  );

  Serial.println(
    "SMART POLYHOUSE STARTED"
  );

  Serial.println(
    "================================"
  );
}

// -----------------------------------------------------
// MAIN LOOP
// -----------------------------------------------------

void loop() {

  // ===================================================
  // WIFI RECONNECT
  // ===================================================

  if (ENABLE_FIREBASE && WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  // ===================================================
  // READ DHT22
  // ===================================================

  float temperature =
    dht.readTemperature();

  float humidity =
    dht.readHumidity();

  // ===================================================
  // READ RAW SOIL MOISTURE
  // ===================================================

  int soilValue =
    analogRead(
      SOIL_PIN
    );

  // ===================================================
  // READ LDR
  // ===================================================

  int ldrState =
    digitalRead(
      LDR_PIN
    );

  // ===================================================
  // READ WATER LEVEL
  // ===================================================

  float waterDistance =
    getWaterDistance();

  int tankPercent =
    getTankPercent(
      waterDistance
    );

  pumpWaterOK = waterDistance >= 0 && waterDistance < LOW_WATER_DISTANCE;
  if (!pumpWaterOK) setPump(false);

  // ===================================================
  // READ DASHBOARD CONTROL
  // ===================================================

  if (
    millis() -
    lastControlRead >=
    CONTROL_INTERVAL
  ) {

    lastControlRead =
      millis();

    readDashboardControl();
  }

  // ===================================================
  // RETURN TO AUTOMATIC MODE
  // ===================================================

  if (
    millis() -
    lastDashboardCommand >
    DASHBOARD_TIMEOUT
  ) {

    dashboardFanControl = false;

    dashboardPumpControl = false;

    dashboardLightControl = false;
  }

  // ===================================================
  // AUTOMATIC CONTROL
  // ===================================================

  automaticControl(temperature, soilValue, ldrState);
  // A missing/low water reading blocks the pump, including a remote request.
  if (waterDistance < 0 || waterDistance >= LOW_WATER_DISTANCE) setPump(false);

  // ===================================================
  // FIREBASE UPLOAD
  // ===================================================

  if (
    millis() -
    lastFirebaseUpload >=
    FIREBASE_INTERVAL
  ) {

    lastFirebaseUpload =
      millis();

    uploadSensorData(
      temperature,
      humidity,
      soilValue,
      tankPercent,
      ldrState
    );

    uploadRelayStatus();
  }

  // ===================================================
  // SERIAL MONITOR
  // ===================================================

  printStatus(
    temperature,
    humidity,
    soilValue,
    ldrState,
    waterDistance,
    tankPercent
  );

  // ===================================================
  // OLED
  // ===================================================

  showDisplay(
    temperature,
    humidity,
    soilValue,
    ldrState,
    tankPercent
  );

  delay(1000);
}
