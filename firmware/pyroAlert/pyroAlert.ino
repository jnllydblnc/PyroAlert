
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <time.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

#include "secrets.h"

// =====================================
// PYROALERT - ESP32 CLOUD FIRMWARE
// EMQX Cloud + Render + PostgreSQL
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

#define OLED_SDA      21
#define OLED_SCL      22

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

#define SMOKE_THRESHOLD      1800
#define SMOKE_WARNING        1200
#define TEMPERATURE_WARNING  45.0
#define FLAME_ACTIVE         LOW

DHT dht(DHT_PIN, DHT_TYPE);

// =====================================
// 4. EMQX CLOUD MQTT CONFIGURATION
// =====================================

const char* MQTT_SERVER =
  "i6d909d0.ala.asia-southeast1.emqxsl.com";

const int MQTT_PORT = 8883;

const char* DEVICE_CODE =
  "PYRO-ESP32-001-ESP32";

const char* MQTT_TOPIC =
  "pyroalert/devices/PYRO-ESP32-001/telemetry";

// =====================================
// 5. EMQX CLOUD CA CERTIFICATE
// DigiCert Global Root G2
// =====================================

const char* MQTT_CA_CERT = R"PEM(
-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
)PEM";

WiFiClientSecure espClient;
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
bool dhtValid = false;

// Shared network status
std::atomic<bool> wifiOnline(false);
std::atomic<bool> mqttOnline(false);

// =====================================
// 8. TELEMETRY QUEUE
// =====================================

struct TelemetryData {
  float temperature;
  float humidity;
  int smokeValue;
  bool flameDetected;
};

QueueHandle_t telemetryQueue = nullptr;
TaskHandle_t networkTaskHandle = nullptr;

// =====================================
// 9. LED AND BUZZER CONTROL
// =====================================

void setLEDs(bool red, bool yellow, bool green) {

  digitalWrite(RED_LED, red ? HIGH : LOW);
  digitalWrite(YELLOW_LED, yellow ? HIGH : LOW);
  digitalWrite(GREEN_LED, green ? HIGH : LOW);

}

void setBuzzer(bool enabled) {

  digitalWrite(
    BUZZER_PIN,
    enabled ? HIGH : LOW
  );

}

// =====================================
// 10. WIFI CONNECTION
// =====================================

void connectWiFi() {

  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  unsigned long currentMillis = millis();

  if (
    previousWiFiAttempt != 0 &&
    currentMillis - previousWiFiAttempt
    < wifiRetryInterval
  ) {
    return;
  }

  previousWiFiAttempt = currentMillis;

  Serial.println("Connecting to Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

}

// =====================================
// 11. NTP TIME SYNCHRONIZATION
// =====================================

bool isTimeSynchronized() {

  time_t now = time(nullptr);

  return now > 1704067200;

}

void synchronizeTime() {

  Serial.println("Synchronizing time with NTP...");

  configTime(
    0,
    0,
    "pool.ntp.org",
    "time.google.com",
    "time.cloudflare.com"
  );

}

// =====================================
// 12. MQTT CONNECTION
// =====================================

void reconnectMQTT() {

  if (
    WiFi.status() != WL_CONNECTED ||
    mqttClient.connected()
  ) {
    return;
  }

  if (!isTimeSynchronized()) {
    return;
  }

  unsigned long currentMillis = millis();

  if (
    previousMqttAttempt != 0 &&
    currentMillis - previousMqttAttempt
    < mqttRetryInterval
  ) {
    return;
  }

  previousMqttAttempt = currentMillis;

  Serial.print("Connecting to EMQX Cloud... ");

  bool connected = mqttClient.connect(
    DEVICE_CODE,
    MQTT_USERNAME,
    MQTT_PASSWORD
  );

  if (connected) {

    mqttOnline.store(true);

    Serial.println("CONNECTED!");

    Serial.print("MQTT Broker: ");
    Serial.println(MQTT_SERVER);

    Serial.print("MQTT Port: ");
    Serial.println(MQTT_PORT);

    Serial.print("MQTT Client ID: ");
    Serial.println(DEVICE_CODE);

    Serial.print("MQTT Topic: ");
    Serial.println(MQTT_TOPIC);

  } else {

    mqttOnline.store(false);

    Serial.print("FAILED. MQTT state: ");
    Serial.println(mqttClient.state());

    espClient.stop();

  }

}

// =====================================
// 13. READ SENSORS
// =====================================

void readSensors() {

  // Read MQ-2 analog output
  smokeRaw = analogRead(MQ2_PIN);

  // Estimate voltage before voltage divider
  float adcVoltage =
    smokeRaw * (3.3 / 4095.0);

  mq2Voltage = adcVoltage * 1.5;

  // Read DHT22
  float newTemperature =
    dht.readTemperature();

  float newHumidity =
    dht.readHumidity();

  dhtValid =
    !isnan(newTemperature) &&
    !isnan(newHumidity);

  if (!isnan(newTemperature)) {
    temperature = newTemperature;
  }

  if (!isnan(newHumidity)) {
    humidity = newHumidity;
  }

  if (!dhtValid) {

    Serial.println(
      "WARNING: DHT22 reading failed."
    );

  }

  // Read flame sensor
  flameDetected =
    digitalRead(FLAME_PIN) == FLAME_ACTIVE;

  // Determine smoke condition
  smokeDetected =
    smokeRaw >= SMOKE_THRESHOLD;

  // Determine fire condition
  fireAlert =
    flameDetected || smokeDetected;

}

// =====================================
// 14. UPDATE ALERTS
// =====================================

void updateAlerts() {

  if (fireAlert) {

    // Fire or high smoke detected
    setLEDs(true, false, false);
    setBuzzer(true);

  } else if (
    temperature >= TEMPERATURE_WARNING ||
    smokeRaw >= SMOKE_WARNING ||
    !dhtValid
  ) {

    // Warning or DHT22 sensor fault
    setLEDs(false, true, false);
    setBuzzer(false);

  } else {

    // Normal condition
    setLEDs(false, false, true);
    setBuzzer(false);

  }

}

// =====================================
// 15. UPDATE OLED DISPLAY
// =====================================

void updateOLED() {

  if (!oledReady) {
    return;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  // Header
  display.setCursor(0, 0);
  display.println("PYROALERT MONITOR");

  display.drawLine(
    0, 10, 127, 10,
    SSD1306_WHITE
  );

  // Temperature
  display.setCursor(0, 15);
  display.print("Temp: ");

  if (dhtValid) {

    display.print(temperature, 1);
    display.println(" C");

  } else {

    display.println("ERROR");

  }

  // Humidity
  display.setCursor(0, 25);
  display.print("Humidity: ");

  if (dhtValid) {

    display.print(humidity, 1);
    display.println(" %");

  } else {

    display.println("ERROR");

  }

  // MQ-2
  display.setCursor(0, 35);
  display.print("MQ2: ");
  display.print(smokeRaw);
  display.print("_");
  display.print(mq2Voltage, 2);
  display.println("V");

  // Flame sensor
  display.setCursor(0, 45);
  display.print("Flame: ");

  display.println(
    flameDetected ? "DETECTED" : "CLEAR"
  );

  // System status
  display.setCursor(0, 55);

  if (fireAlert) {

    display.print("STATUS: FIRE ALERT");

  } else if (
    temperature >= TEMPERATURE_WARNING ||
    smokeRaw >= SMOKE_WARNING
  ) {

    display.print("STATUS: WARNING");

  } else if (!dhtValid) {

    display.print("STATUS: DHT ERROR");

  } else {

    display.print("STATUS: NORMAL");

  }

  display.display();

}

// =====================================
// 16. SERIAL MONITOR OUTPUT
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

  Serial.print("DHT22: ");
  Serial.println(dhtValid ? "OK" : "ERROR");

  Serial.print("MQ2 Raw: ");
  Serial.println(smokeRaw);

  Serial.print("MQ2 Estimated AO Voltage: ");
  Serial.print(mq2Voltage);
  Serial.println(" V");

  Serial.print("Flame: ");

  Serial.println(
    flameDetected ? "DETECTED" : "CLEAR"
  );

  Serial.print("Wi-Fi: ");

  Serial.println(
    wifiOnline.load()
      ? "CONNECTED"
      : "DISCONNECTED"
  );

  Serial.print("MQTT: ");

  Serial.println(
    mqttOnline.load()
      ? "CONNECTED"
      : "DISCONNECTED"
  );

  Serial.print("NTP Time: ");

  Serial.println(
    isTimeSynchronized()
      ? "SYNCHRONIZED"
      : "WAITING"
  );

  Serial.print("Smoke Threshold: ");

  Serial.println(
    smokeDetected ? "HIGH" : "NORMAL"
  );

  Serial.print("Fire Alert: ");

  Serial.println(
    fireAlert ? "ACTIVE" : "INACTIVE"
  );

  Serial.println("===============================");

}

// =====================================
// 17. QUEUE SENSOR TELEMETRY
// =====================================

void queueTelemetry() {

  if (telemetryQueue == nullptr) {
    return;
  }

  TelemetryData data;

  data.temperature = temperature;
  data.humidity = humidity;
  data.smokeValue = smokeRaw;
  data.flameDetected = flameDetected;

  // Store latest sensor reading
  xQueueOverwrite(
    telemetryQueue,
    &data
  );

}

// =====================================
// 18. PUBLISH MQTT TELEMETRY
// =====================================

void publishTelemetry() {

  if (
    !mqttClient.connected() ||
    telemetryQueue == nullptr
  ) {
    return;
  }

  TelemetryData data;

  if (
    xQueuePeek(
      telemetryQueue,
      &data,
      0
    ) != pdTRUE
  ) {
    return;
  }

  char payload[200];

  snprintf(
    payload,
    sizeof(payload),
    "{\"temperature\":%.2f,"
    "\"humidity\":%.2f,"
    "\"smoke_value\":%d,"
    "\"flame_detected\":%s}",
    data.temperature,
    data.humidity,
    data.smokeValue,
    data.flameDetected ? "true" : "false"
  );

  bool published = mqttClient.publish(
    MQTT_TOPIC,
    payload
  );

  if (published) {

    Serial.println();

    Serial.println(
      "MQTT TELEMETRY PUBLISHED:"
    );

    Serial.println(payload);

  } else {

    Serial.println(
      "MQTT telemetry publish FAILED."
    );

  }

}

// =====================================
// 19. NETWORK BACKGROUND TASK
// =====================================

void networkTask(void* parameter) {

  bool wifiMessageShown = false;
  bool timeMessageShown = false;

  // Configure TLS
  espClient.setCACert(MQTT_CA_CERT);
  espClient.setHandshakeTimeout(5);

  // Configure MQTT
  mqttClient.setServer(
    MQTT_SERVER,
    MQTT_PORT
  );

  mqttClient.setKeepAlive(30);
  mqttClient.setSocketTimeout(3);
  mqttClient.setBufferSize(256);

  while (true) {

    // Maintain Wi-Fi connection
    if (WiFi.status() != WL_CONNECTED) {

      wifiOnline.store(false);
      mqttOnline.store(false);

      if (wifiMessageShown) {

        Serial.println("Wi-Fi disconnected.");

        mqttClient.disconnect();
        espClient.stop();

      }

      wifiMessageShown = false;
      timeMessageShown = false;

      connectWiFi();

    } else {

      wifiOnline.store(true);

      if (!wifiMessageShown) {

        Serial.println();
        Serial.println("Wi-Fi connected!");

        Serial.print("ESP32 IP Address: ");
        Serial.println(WiFi.localIP());

        Serial.print("Wi-Fi Signal: ");
        Serial.print(WiFi.RSSI());
        Serial.println(" dBm");

        wifiMessageShown = true;

        synchronizeTime();

      }

      // Wait for valid NTP time
      if (isTimeSynchronized()) {

        if (!timeMessageShown) {

          Serial.println(
            "NTP time synchronized successfully."
          );

          time_t now = time(nullptr);

          Serial.print("Current UTC Time: ");
          Serial.println(ctime(&now));

          timeMessageShown = true;

        }

        // Maintain MQTT connection
        reconnectMQTT();

        if (mqttClient.connected()) {

          mqttClient.loop();

          mqttOnline.store(
            mqttClient.connected()
          );

          unsigned long currentMillis =
            millis();

          // Publish every 5 seconds
          if (
            currentMillis - previousMqttPublish
            >= mqttPublishInterval
          ) {

            previousMqttPublish =
              currentMillis;

            publishTelemetry();

          }

        } else {

          mqttOnline.store(false);

        }

      }

    }

    vTaskDelay(pdMS_TO_TICKS(50));

  }

}

// =====================================
// 20. SETUP
// =====================================

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("================================");
  Serial.println("       PYROALERT SYSTEM");
  Serial.println("       CLOUD EDITION");
  Serial.println("================================");

  // Configure GPIO pins
  pinMode(MQ2_PIN, INPUT);
  pinMode(FLAME_PIN, INPUT);

  pinMode(RED_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);

  pinMode(BUZZER_PIN, OUTPUT);

  setLEDs(false, false, false);
  setBuzzer(false);

  // Configure ADC
  analogReadResolution(12);

  analogSetPinAttenuation(
    MQ2_PIN,
    ADC_11db
  );

  // Initialize OLED
  Wire.begin(
    OLED_SDA,
    OLED_SCL
  );

  if (
    display.begin(
      SSD1306_SWITCHCAPVCC,
      OLED_ADDRESS
    )
  ) {

    oledReady = true;

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);

    display.println("PYROALERT");
    display.println("CLOUD EDITION");
    display.println();
    display.println("Initializing...");

    display.display();

    Serial.println("OLED initialized.");

  } else {

    Serial.println(
      "OLED initialization failed!"
    );

  }

  // Initialize sensors
  dht.begin();

  Serial.println("DHT22 initialized.");
  Serial.println("MQ-2 initialized.");
  Serial.println("Flame sensor initialized.");
  Serial.println("Buzzer initialized.");

  // Create telemetry queue
  telemetryQueue = xQueueCreate(
    1,
    sizeof(TelemetryData)
  );

  if (telemetryQueue == nullptr) {

    Serial.println(
      "ERROR: Telemetry queue creation failed."
    );

  } else {

    // Start network task on Core 0
    BaseType_t taskResult =
      xTaskCreatePinnedToCore(
        networkTask,
        "PyroAlertNetwork",
        16384,
        nullptr,
        1,
        &networkTaskHandle,
        0
      );

    if (taskResult != pdPASS) {

      Serial.println(
        "ERROR: Network task creation failed."
      );

    } else {

      Serial.println(
        "Network background task started."
      );

    }

  }

  Serial.println("MQ-2 sensor warming up...");
  Serial.println("PYROALERT INITIALIZED");

}

// =====================================
// 21. MAIN LOOP
// =====================================

void loop() {

  unsigned long currentMillis = millis();

  // Read sensors every 2 seconds
  if (
    currentMillis - previousRead
    >= readInterval
  ) {

    previousRead = currentMillis;

    // Read physical sensors
    readSensors();

    // Update local fire alarm
    updateAlerts();

    // Update OLED display
    updateOLED();

    // Display sensor readings
    printReadings();

    // Send readings to network task
    queueTelemetry();

  }

  delay(10);

}
