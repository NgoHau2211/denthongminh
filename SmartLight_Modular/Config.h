#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

namespace Config {

// ---------- Wi-Fi ----------
static const char WIFI_SSID[] = "Iot";
static const char WIFI_PASSWORD[] = "88888888";

static const char AP_SSID[] = "ESP32-DEN-THONG-MINH";
static const char AP_PASSWORD[] = "12345678";

// ---------- MQTT / Raspberry Pi ----------
// Bật sau khi đã điền Wi-Fi và địa chỉ Raspberry Pi.
constexpr bool MQTT_ENABLED = true;
static const char MQTT_HOST[] = "192.168.137.206";
constexpr uint16_t MQTT_PORT = 1883;
static const char MQTT_USERNAME[] = "smartlight";
static const char MQTT_PASSWORD[] = "SL-Iot-4dB7wQ9nT2xK6pR8";
constexpr uint32_t TELEMETRY_INTERVAL_MS = 1000;
constexpr uint32_t MQTT_RECONNECT_INTERVAL_MS = 5000;

// ---------- Chân kết nối ----------
constexpr int RADAR_RX_PIN = 16;   // Nối UART_TX của LD2410B
constexpr int RADAR_TX_PIN = 17;   // Nối UART_RX của LD2410B
constexpr uint32_t RADAR_BAUD = 256000;

constexpr int LDR_PIN = 34;
constexpr int RELAY_PIN = 26;

// true: relay kích mức LOW; false: relay kích mức HIGH.
constexpr bool RELAY_ACTIVE_LOW = false;

// ---------- Hiệu chuẩn LDR ----------
// Thay bằng ADC đo thực tế khi rất tối và rất sáng.
constexpr int ADC_DARK = 3500;
constexpr int ADC_BRIGHT = 500;

// ---------- Cấu hình mặc định ----------
constexpr uint8_t GATE_COUNT = 9;
constexpr uint8_t DEFAULT_RADAR_THRESHOLD = 8;
constexpr uint8_t DEFAULT_MAX_RADAR_GATE = GATE_COUNT - 1;
constexpr float DEFAULT_LIGHT_THRESHOLD = 50.0f;
constexpr float DEFAULT_LIGHT_OFF_THRESHOLD = 55.0f;
constexpr bool DEFAULT_LIGHT_SENSOR_ENABLED = true;
constexpr uint8_t DEFAULT_REQUIRED_HITS = 3;
constexpr uint32_t DEFAULT_NO_PERSON_DELAY_MS = 30000;
constexpr uint32_t DEFAULT_BASELINE_DURATION_MS = 60000;
constexpr uint32_t DEFAULT_MANUAL_TIMEOUT_MS = 0;

constexpr uint32_t LDR_READ_INTERVAL_MS = 200;
constexpr uint32_t RADAR_OFFLINE_MS = 2000;
constexpr uint32_t ENGINEERING_RETRY_MS = 10000;
constexpr uint32_t WIFI_RECONNECT_INTERVAL_MS = 10000;

}  // namespace Config

#endif
