#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>


// ===============================
// CHÂN GPIO
// ===============================
#define GAS_SENSOR_PIN 35
#define FLAME_SENSOR_PIN 34
#define BUZZER_PIN 25

// ===============================
// SERIAL
// ===============================
#define SERIAL_BAUD 115200

// ===============================
// WiFi & MQTT
// ===============================
#define WIFI_SSID "QuangHa"
#define WIFI_PASSWORD "66668888"
#define MQTT_BROKER "192.168.12.163" // IP Raspberry Pi
#define MQTT_PORT 1883
#define MQTT_USER "" // Để trống nếu broker không cần auth
#define MQTT_PASSWORD ""

// MQTT Topics
#define MQTT_TOPIC_GAS "home/fire-alarm/gas"
#define MQTT_TOPIC_FLAME "home/fire-alarm/flame"
#define MQTT_TOPIC_STATUS "home/fire-alarm/status"
#define MQTT_TOPIC_BUZZER "home/fire-alarm/buzzer"
#define MQTT_TOPIC_SENSOR_STATUS "home/fire-alarm/sensor_status"
#define MQTT_TOPIC_COMMAND "home/fire-alarm/command"
#define MQTT_TOPIC_TELEMETRY "home/fire-alarm/telemetry"

// ===============================
// THỜI GIAN
// ===============================
#define STARTUP_DELAY_MS 30000
#define READ_INTERVAL_MS 200
#define PRINT_INTERVAL_MS 1000

// Phát hiện liên tiếp 5 lần mới xác nhận
#define CONFIRM_COUNT 5

// ===============================
// LOGIC CẢM BIẾN
// ===============================

#define GAS_ACTIVE_LEVEL HIGH
#define FLAME_ACTIVE_LEVEL HIGH

// ===============================
// BUZZER
// ===============================

#define BUZZER_ON HIGH
#define BUZZER_OFF LOW

// ===============================
// BIẾN
// ===============================

// WiFi & MQTT
WiFiClient espClient;
PubSubClient mqttClient(espClient);

unsigned long lastMqttPublish = 0;
unsigned long lastMqttAttempt = 0;
#define MQTT_PUBLISH_INTERVAL 1000 // Publish mỗi 1 giây
#define MQTT_RETRY_INTERVAL 5000

int gasRaw = HIGH;
int flameRaw = HIGH;

int gasCount = 0;
int flameCount = 0;

bool gasDetected = false;
bool flameDetected = false;

bool systemReady = false;

unsigned long startupTime = 0;
unsigned long lastReadTime = 0;
unsigned long lastPrintTime = 0;
unsigned long lastBuzzerToggle = 0;

bool buzzerState = false;

// ===============================
// TRẠNG THÁI
// ===============================

enum AlarmState { NORMAL, GAS_WARNING, FLAME_WARNING, FIRE_ALARM };

AlarmState currentState = NORMAL;
AlarmState lastState = NORMAL;

// =====================================================
// WiFi & MQTT FUNCTIONS
// =====================================================

void setupWiFi() {
  Serial.println();
  Serial.print("Connecting to WiFi: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("WiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println();
    Serial.println("WiFi connection failed!");
  }
}

void setupMQTT() {
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setBufferSize(256);
  mqttClient.setSocketTimeout(5);
  mqttClient.setKeepAlive(15);
  Serial.println("MQTT configured");
}

void reconnectMQTT() {
  if (mqttClient.connected())
    return;

  if (millis() - lastMqttAttempt < MQTT_RETRY_INTERVAL)
    return;

  lastMqttAttempt = millis();
  Serial.print("Attempting MQTT connection...");

  String clientId = "ESP32FireAlarm_";
  clientId += String((uint32_t)ESP.getEfuseMac(), HEX);

  bool connected;
  if (strlen(MQTT_USER) > 0) {
    connected = mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD,
                                   MQTT_TOPIC_STATUS, 1, true, "offline");
  } else {
    connected = mqttClient.connect(clientId.c_str(), MQTT_TOPIC_STATUS, 1, true,
                                   "offline");
  }

  if (connected) {
    Serial.println("connected");
    mqttClient.publish(MQTT_TOPIC_STATUS, "online", true);
    mqttClient.publish(MQTT_TOPIC_SENSOR_STATUS, "OK", true);
    mqttClient.subscribe(MQTT_TOPIC_COMMAND);
  } else {
    Serial.print("failed, rc=");
    Serial.println(mqttClient.state());
  }
}

void publishMQTT() {
  unsigned long now = millis();

  if (now - lastMqttPublish < MQTT_PUBLISH_INTERVAL)
    return;

  lastMqttPublish = now;

  if (!mqttClient.connected()) {
    reconnectMQTT();
  }

  if (mqttClient.connected()) {
    // Gửi dữ liệu gas
    char gasMsg[10];
    snprintf(gasMsg, sizeof(gasMsg), "%d", gasDetected ? 1 : 0);
    mqttClient.publish(MQTT_TOPIC_GAS, gasMsg);

    // Gửi dữ liệu flame
    char flameMsg[10];
    snprintf(flameMsg, sizeof(flameMsg), "%d", flameDetected ? 1 : 0);
    mqttClient.publish(MQTT_TOPIC_FLAME, flameMsg);

    // Gửi trạng thái hệ thống
    const char *statusMsg;
    switch (currentState) {
    case NORMAL:
      statusMsg = "NORMAL";
      break;
    case GAS_WARNING:
      statusMsg = "GAS";
      break;
    case FLAME_WARNING:
      statusMsg = "FLAME";
      break;
    case FIRE_ALARM:
      statusMsg = "FIRE";
      break;
    default:
      statusMsg = "UNKNOWN";
    }
    mqttClient.publish(MQTT_TOPIC_STATUS, statusMsg);

    // Gửi trạng thái buzzer
    char buzzerMsg[10];
    snprintf(buzzerMsg, sizeof(buzzerMsg), "%d", buzzerState ? 1 : 0);
    mqttClient.publish(MQTT_TOPIC_BUZZER, buzzerMsg);

    // Gửi dữ liệu telemetry dạng JSON để Raspberry Pi dễ xử lý
    char telemetry[220];
    int telemetryLen = snprintf(
        telemetry, sizeof(telemetry),
        "{\"gas\":%d,\"flame\":%d,\"status\":\"%s\",\"buzzer\":%d,"
        "\"gasDetected\":%s,\"flameDetected\":%s,\"uptimeMs\":%lu,\"rssi\":%d}",
        gasDetected ? 1 : 0, flameDetected ? 1 : 0, statusMsg,
        buzzerState ? 1 : 0, gasDetected ? "true" : "false",
        flameDetected ? "true" : "false", static_cast<unsigned long>(millis()),
        WiFi.RSSI());

    if (telemetryLen > 0 &&
        telemetryLen < static_cast<int>(sizeof(telemetry))) {
      mqttClient.publish(MQTT_TOPIC_TELEMETRY, telemetry, true);
    }
  }
}

// =====================================================
// SETUP
// =====================================================

void setup() {
  Serial.begin(SERIAL_BAUD);

  pinMode(GAS_SENSOR_PIN, INPUT);
  pinMode(FLAME_SENSOR_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(BUZZER_PIN, BUZZER_OFF);

  startupTime = millis();

  Serial.println();
  Serial.println("====================================");
  Serial.println("     HE THONG CANH BAO CHAY");
  Serial.println("              ESP32");
  Serial.println("====================================");

  Serial.println("MQ-2  -> GPIO 35");
  Serial.println("FLAME -> GPIO 34");
  Serial.println("BUZZER -> GPIO 25");

  Serial.println();
  Serial.println("Dang cho MQ-2 on dinh 30 giay...");

  // Cài đặt WiFi và MQTT
  setupWiFi();
  setupMQTT();

  // Kết nối MQTT ngay sau khi boot để tránh mất dữ liệu
  if (WiFi.status() == WL_CONNECTED) {
    reconnectMQTT();
  }
}

// =====================================================
// ĐỌC CẢM BIẾN
// =====================================================

void readSensors() {
  gasRaw = digitalRead(GAS_SENSOR_PIN);
  flameRaw = digitalRead(FLAME_SENSOR_PIN);

  bool gasNow = (gasRaw == GAS_ACTIVE_LEVEL);

  bool flameNow = (flameRaw == FLAME_ACTIVE_LEVEL);

  // -------------------------------
  // Xác nhận gas
  // -------------------------------

  if (gasNow) {
    if (gasCount < CONFIRM_COUNT)
      gasCount++;
  } else {
    gasCount = 0;
  }

  // -------------------------------
  // Xác nhận lửa
  // -------------------------------

  if (flameNow) {
    if (flameCount < CONFIRM_COUNT)
      flameCount++;
  } else {
    flameCount = 0;
  }

  // -------------------------------
  // Kết luận
  // -------------------------------

  gasDetected = (gasCount >= CONFIRM_COUNT);

  flameDetected = (flameCount >= CONFIRM_COUNT);
}

// =====================================================
// XỬ LÝ CẢNH BÁO
// =====================================================

void updateAlarm() {
  if (gasDetected && flameDetected) {
    currentState = FIRE_ALARM;
  } else if (gasDetected) {
    currentState = GAS_WARNING;
  } else if (flameDetected) {
    currentState = FLAME_WARNING;
  } else {
    currentState = NORMAL;
  }

  // Chỉ thông báo khi trạng thái thay đổi
  if (currentState != lastState) {
    Serial.println();

    switch (currentState) {
    case NORMAL:
      Serial.println("STATUS:NORMAL");
      Serial.println(">>> HE THONG BINH THUONG");
      break;

    case GAS_WARNING:
      Serial.println("STATUS:GAS");
      Serial.println(">>> CANH BAO: PHAT HIEN GAS/KHOI");
      break;

    case FLAME_WARNING:
      Serial.println("STATUS:FLAME");
      Serial.println(">>> CANH BAO: PHAT HIEN LUA");
      break;

    case FIRE_ALARM:
      Serial.println("STATUS:FIRE");
      Serial.println(">>> BAO CHAY: GAS + LUA");
      break;
    }

    lastState = currentState;
  }
}

// =====================================================
// BUZZER
// =====================================================

void updateBuzzer() {
  if (currentState == NORMAL) {
    buzzerState = false;
    digitalWrite(BUZZER_PIN, BUZZER_OFF);
    return;
  }

  unsigned long now = millis();

  if (now - lastBuzzerToggle >= 250) {
    lastBuzzerToggle = now;

    buzzerState = !buzzerState;

    digitalWrite(BUZZER_PIN, buzzerState ? BUZZER_ON : BUZZER_OFF);
  }
}

// =====================================================
// HIỂN THỊ SERIAL
// =====================================================

void printSensorData() {
  Serial.print("GAS=");
  Serial.print(gasRaw);

  Serial.print(" | FLAME=");
  Serial.print(flameRaw);

  Serial.print(" | GAS_DETECTED=");
  Serial.print(gasDetected ? "1" : "0");

  Serial.print(" | FLAME_DETECTED=");
  Serial.println(flameDetected ? "1" : "0");
}

// =====================================================
// LOOP
// =====================================================

void loop() {
  // ===============================
  // CHỜ MQ-2 ỔN ĐỊNH
  // ===============================

  if (!systemReady) {
    digitalWrite(BUZZER_PIN, BUZZER_OFF);

    if (millis() - startupTime >= STARTUP_DELAY_MS) {
      systemReady = true;

      Serial.println();
      Serial.println("====================================");
      Serial.println("SYSTEM:READY");
      Serial.println(">>> HE THONG SAN SANG");
      Serial.println("====================================");

      lastReadTime = millis();
      lastPrintTime = millis();
    }

    return;
  }

  // ===============================
  // ĐỌC CẢM BIẾN
  // ===============================

  if (millis() - lastReadTime >= READ_INTERVAL_MS) {
    lastReadTime = millis();

    readSensors();

    updateAlarm();

    updateBuzzer();
  }

  // ===============================
  // GỬI DỮ LIỆU MQTT
  // ===============================

  publishMQTT();

  // Duy trì kết nối MQTT
  mqttClient.loop();

  // ===============================
  // CHỈ IN MỖI 1 GIÂY
  // ===============================

  if (millis() - lastPrintTime >= PRINT_INTERVAL_MS) {
    lastPrintTime = millis();

    printSensorData();
  }
}