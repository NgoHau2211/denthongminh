#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    WIFI_STATUS_DISCONNECTED = 0,
    WIFI_STATUS_CONNECTING,
    WIFI_STATUS_CONNECTED,
    WIFI_STATUS_TIMEOUT_FAILED,
    WIFI_STATUS_AUTH_ERROR
} wifi_conn_state_t;

typedef enum {
    SIGNAL_EXCELLENT = 0, // >= -50 dBm
    SIGNAL_GOOD,          // -50 to -70 dBm
    SIGNAL_WEAK,          // -70 to -85 dBm
    SIGNAL_POOR,          // < -85 dBm
    SIGNAL_DISCONNECTED
} wifi_signal_quality_t;

typedef struct {
    char ssid[32];
    char password[32];
    int maxAttempts;
    int currentAttempt;
    wifi_conn_state_t state;
    unsigned long lastAttemptTime;
    unsigned long retryIntervalMs;
    char ipAddress[16];
} wifi_manager_t;

// Khởi tạo WiFi Manager
void wifi_manager_init(wifi_manager_t *mgr, const char *ssid, const char *password, int maxAttempts, unsigned long retryIntervalMs);

// Bắt đầu kết nối
void wifi_manager_connect(wifi_manager_t *mgr);

// Tiến hành 1 bước kiểm tra chu kỳ kết nối (polling loop)
// Trả về true nếu trạng thái kết nối vừa thành công
bool wifi_manager_step(wifi_manager_t *mgr, unsigned long currentTimeMs);

// Kiểm tra xem có đang kết nối WiFi không
bool wifi_manager_is_connected(const wifi_manager_t *mgr);

// Đánh giá chất lượng sóng WiFi qua RSSI
wifi_signal_quality_t wifi_evaluate_rssi(int rssiDbm);

// Lấy tên trạng thái chuỗi
const char* wifi_state_to_string(wifi_conn_state_t state);

// Xử lý sự kiện mất mạng và tự động kích hoạt kết nối lại
void wifi_manager_handle_loss(wifi_manager_t *mgr, unsigned long currentTimeMs);

#ifdef __cplusplus
}
#endif

#endif // WIFI_MANAGER_H
