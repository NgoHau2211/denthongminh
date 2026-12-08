#ifndef ESP_HAL_H
#define ESP_HAL_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Các mức logic chuẩn
#ifndef HIGH
#define HIGH 1
#endif

#ifndef LOW
#define LOW 0
#endif

// Trạng thái WiFi chuẩn mô phỏng ESP32 WiFi
typedef enum {
    MOCK_WL_IDLE_STATUS     = 0,
    MOCK_WL_NO_SSID_AVAIL   = 1,
    MOCK_WL_CONNECTED       = 3,
    MOCK_WL_CONNECT_FAILED  = 4,
    MOCK_WL_CONNECTION_LOST = 5,
    MOCK_WL_DISCONNECTED    = 6
} mock_wl_status_t;

// Khai báo các hàm HAL (sẽ được Mock khi test hoặc gọi driver thật khi nạp ESP)
int hal_gpio_read(int pin);
void hal_gpio_write(int pin, int val);
int hal_adc_read(int pin);
unsigned long hal_millis(void);
void hal_delay(unsigned long ms);

// WiFi HAL
void hal_wifi_begin(const char *ssid, const char *password);
mock_wl_status_t hal_wifi_status(void);
const char* hal_wifi_get_ip(void);
int hal_wifi_get_rssi(void);

#ifdef __cplusplus
}
#endif

#endif // ESP_HAL_H
