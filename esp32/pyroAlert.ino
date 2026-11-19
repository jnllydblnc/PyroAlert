#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// =====================================
// PYROALERT - ESP32 FIRMWARE
// Wi-Fi + MQTT + Sensor Monitoring
// =====================================

// =====================================
// 1. PIN CONFIGURATION
// =====================================

#define MQ2_PIN       34
#define DHT_PIN       4
#define FLAME_PIN     27

#define RED_LED       25
#define YELLOW_LED    26
#define GREEN_LED     32

#define BUZZER_PIN    18

#define DHT_TYPE      DHT22

// =====================================
// 2. OLED CONFIGURATION
// =====================================

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define OLED_ADDRESS  0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

bool oledReady = false;

// =====================================
// 3. SENSOR CONFIGURATION
// =====================================

#define SMOKE_THRESHOLD 1800
#define SMOKE_WARNING   1200
#define FLAME_ACTIVE    LOW

DHT dht(DHT_PIN, DHT_TYPE);

// =====================================
// 4. WIFI CONFIGURATION
// =====================================

const char* WIFI_SSID = "RICHOCO";

// Enter your Wi-Fi password locally.
// Do not share it publicly or commit it to GitHub.
const char* WIFI_PASSWORD = "fevrier@022904";

// =====================================
// 5. MQTT CONFIGURATION
// =====================================

const char* MQTT_SERVER = "192.168.0.100";
const int MQTT_PORT = 1883;

const char* DEVICE_CODE = "PYRO-ESP32-001-ESP32";

const char* MQTT_TOPIC =
  "pyroalert/devices/PYRO-ESP32-001/telemetry";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

// =====================================
// 6. TIMING CONFIGURATION
// =====================================

unsigned long previousRead = 0;
const unsigned long readInterval = 2000;

unsigned long previousMqttPublish = 0;
const unsigned long mqttPublishInterval = 5000;

unsigned long previousWiFiAttempt = 0;
const unsigned long wifiRetryInterval = 10000;

unsigned long previousMqttAttempt = 0;
const unsigned long mqttRetryInterval = 5000;

// =====================================
// 7. SENSOR VARIABLES
// =====================================

float temperature = 0.0;
float humidity = 0.0;

int smokeRaw = 0;
float mq2Voltage = 0.0;

bool flameDetected = false;
bool smokeDetected = false;
bool fireAlert = false;

// =====================================
// 8. LED AND BUZZER CONTROL
// =====================================

void setLEDs(bool red, bool yellow, bool green) {
  digitalWrite(RED_LED, red ? HIGH : LOW);
  digitalWrite(YELLOW_LED, yellow ? HIGH : LOW);
  digitalWrite(GREEN_LED, green ? HIGH : LOW);
}

void setBuzzer(bool enabled) {
  digitalWrite(BUZZER_PIN, enabled ? HIGH : LOW);
}

// =====================================
// 9. WIFI CONNECTION
// =====================================

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  unsigned long currentMillis = millis();

  if (currentMillis - previousWiFiAttempt < wifiRetryInterval &&
      previousWiFiAttempt != 0) {
    return;
  }

  previousWiFiAttempt = currentMillis;

  Serial.println("Connecting to Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// =====================================
// 10. MQTT CONNECTION
// =====================================

void reconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED ||
      mqttClient.connected()) {
    return;
  }

  unsigned long currentMillis = millis();

  if (currentMillis - previousMqttAttempt < mqttRetryInterval) {
    return;
  }

  previousMqttAttempt = currentMillis;

  Serial.print("Connecting to MQTT broker... ");

  if (mqttClient.connect(DEVICE_CODE)) {
    Serial.println("CONNECTED!");

    Serial.print("MQTT Topic: ");
    Serial.println(MQTT_TOPIC);
  } else {
    Serial.print("FAILED. MQTT state: ");
    Serial.println(mqttClient.state());
  }
}

// =====================================
// 11. READ SENSORS
// =====================================

void readSensors() {

  // Read MQ-2 analog output
  smokeRaw = analogRead(MQ2_PIN);

  // Estimate sensor output voltage before divider
  float adcVoltage = smokeRaw * (3.3 / 4095.0);
  mq2Voltage = adcVoltage * 1.5;

  // Read DHT22
  float newTemperature = dht.readTemperature();
  float newHumidity = dht.readHumidity();

  if (!isnan(newTemperature)) {
    temperature = newTemperature;
  }

  if (!isnan(newHumidity)) {
    humidity = newHumidity;
  }

  // Read flame sensor
  flameDetected =
    (digitalRead(FLAME_PIN) == FLAME_ACTIVE);

  // Determine smoke and fire conditions
  smokeDetected = (smokeRaw >= SMOKE_THRESHOLD);

  fireAlert = flameDetected || smokeDetected;
}

// =====================================
// 12. UPDATE ALERTS
// =====================================

void updateAlerts() {

  if (fireAlert) {

    // Fire or high smoke detected
    setLEDs(true, false, false);
    setBuzzer(true);

  } else if (temperature >= 45 ||
             smokeRaw >= SMOKE_WARNING) {

    // Warning condition
    setLEDs(false, true, false);
    setBuzzer(false);

  } else {

    // Normal condition
    setLEDs(false, false, true);
    setBuzzer(false);
  }
}

// =====================================
// 13. UPDATE OLED DISPLAY
// =====================================

void updateOLED() {

  if (!oledReady) {
    return;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Header
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("PYROALERT MONITOR");

  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  // Temperature
  display.setCursor(0, 15);
  display.print("Temp: ");
  display.print(temperature, 1);
  display.println(" C");

  // Humidity
  display.setCursor(0, 25);
  display.print("Humidity: ");
  display.print(humidity, 1);
  display.println(" %");

  // Smoke
  display.setCursor(0, 35);
  display.print("MQ2: ");
  display.print(smokeRaw);

  display.print("_");
  display.print(mq2Voltage, 2);
  display.println("V");

  // Flame
  display.setCursor(0, 45);
  display.print("Flame: ");
  display.println(flameDetected ? "DETECTED" : "CLEAR");

  // System status
  display.setCursor(0, 55);

  if (fireAlert) {
    display.print("STATUS: FIRE ALERT");
  } else if (temperature >= 45 ||
             smokeRaw >= SMOKE_WARNING) {
    display.print("STATUS: WARNING");
  } else {
    display.print("STATUS: NORMAL");
  }

  display.display();
}

// =====================================
// 14. SERIAL MONITOR OUTPUT
// =====================================

void printReadings() {

  Serial.println();
  Serial.println("========== PYROALERT ==========");

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" C");

  Serial.print("Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  Serial.print("MQ2 Raw: ");
  Serial.println(smokeRaw);

  Serial.print("MQ2 Estimated AO Voltage: ");
  Serial.print(mq2Voltage);
  Serial.println(" V");

  Serial.print("Flame: ");
  Serial.println(flameDetected ? "DETECTED" : "CLEAR");

  Serial.print("Wi-Fi: ");
  Serial.println(
    WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED"
  );

  Serial.print("MQTT: ");
  Serial.println(
    mqttClient.connected() ? "CONNECTED" : "DISCONNECTED"
  );

  Serial.print("Smoke Threshold: ");
  Serial.println(smokeDetected ? "HIGH" : "NORMAL");

  Serial.print("Fire Alert: ");
  Serial.println(fireAlert ? "ACTIVE" : "INACTIVE");

  Serial.println("===============================");
}

// =====================================
// 15. PUBLISH MQTT TELEMETRY
// =====================================

void publishTelemetry() {

  if (!mqttClient.connected()) {
    return;
  }

  char payload[200];

  snprintf(
    payload,
    sizeof(payload),
    "{\"temperature\":%.2f,\"humidity\":%.2f,\"smoke_value\":%d,\"flame_detected\":%s}",
    temperature,
    humidity,
    smokeRaw,
    flameDetected ? "true" : "false"
  );

  bool published = mqttClient.publish(
    MQTT_TOPIC,
    payload
  );

  if (published) {
    Serial.println();
    Serial.println("MQTT TELEMETRY PUBLISHED:");
    Serial.println(payload);
  } else {
    Serial.println("MQTT telemetry publish FAILED.");
  }
}

// =====================================
// 16. SETUP
// =====================================

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("================================");
  Serial.println("       PYROALERT SYSTEM");
  Serial.println("================================");

  // Configure GPIO pins
  pinMode(FLAME_PIN, INPUT);

  pinMode(RED_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);

  pinMode(BUZZER_PIN, OUTPUT);

  setLEDs(false, false, false);
  setBuzzer(false);

  // Configure ADC
  analogReadResolution(12);
  analogSetPinAttenuation(MQ2_PIN, ADC_11db);

  // Initialize I2C OLED
  Wire.begin(21, 22);

  if (display.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS
      )) {

    oledReady = true;

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);

    display.println("PYROALERT");
    display.println();
    display.println("Initializing...");
    display.display();

    Serial.println("OLED initialized.");

  } else {
    Serial.println("OLED initialization failed!");
  }

  // Initialize DHT22
  dht.begin();

  Serial.println("DHT22 initialized.");
  Serial.println("MQ-2 initialized.");
  Serial.println("Flame sensor initialized.");

  // Configure MQTT
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setKeepAlive(30);
  mqttClient.setBufferSize(256);

  // Start Wi-Fi connection
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  previousWiFiAttempt = millis();

  Serial.println("Connecting to Wi-Fi...");
  Serial.println("MQ-2 sensor warming up...");

  Serial.println("PYROALERT INITIALIZED");
}

// =====================================
// 17. MAIN LOOP
// =====================================

void loop() {

  unsigned long currentMillis = millis();

  // Maintain Wi-Fi connection
  if (WiFi.status() != WL_CONNECTED) {

    if (mqttClient.connected()) {
      mqttClient.disconnect();
    }

    connectWiFi();

  } else {

    // Print Wi-Fi information once connected
    static bool wifiMessageShown = false;

    if (!wifiMessageShown) {
      Serial.println();
      Serial.println("Wi-Fi connected!");

      Serial.print("ESP32 IP Address: ");
      Serial.println(WiFi.localIP());

      wifiMessageShown = true;
    }

    // Maintain MQTT connection
    reconnectMQTT();
  }

  // Process MQTT network traffic
  if (mqttClient.connected()) {
    mqttClient.loop();
  }

  // Read sensors every 2 seconds
  if (currentMillis - previousRead >= readInterval) {

    previousRead = currentMillis;

    readSensors();
    updateAlerts();
    updateOLED();
    printReadings();
  }

  // Publish telemetry every 30 seconds
  if (currentMillis - previousMqttPublish >=
      mqttPublishInterval) {

    previousMqttPublish = currentMillis;

    publishTelemetry();
  }
}