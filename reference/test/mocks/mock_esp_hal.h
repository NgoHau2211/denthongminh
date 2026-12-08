#ifndef MOCK_ESP_HAL_H
#define MOCK_ESP_HAL_H

#include "esp_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_PIN_COUNT 40
#define MAX_SEQUENCE_LEN 64

// Reset toàn bộ Mock State
void mock_hal_reset(void);

// Cài đặt dữ liệu giả cho chân GPIO đơn lẻ
void mock_hal_set_gpio_read(int pin, int value);

// Nạp chuỗi dữ liệu giả theo chuỗi thời gian (mô phỏng chu kỳ đọc cảm biến)
void mock_hal_set_gpio_sequence(int pin, const int *values, int length);

// Cài đặt dữ liệu giả ADC (0 - 4095)
void mock_hal_set_adc_read(int pin, int value);

// Giả lập thời gian millis()
void mock_hal_set_millis(unsigned long ms);
void mock_hal_advance_millis(unsigned long deltaMs);

// Giả lập trạng thái WiFi
void mock_hal_set_wifi_status(mock_wl_status_t status);
void mock_hal_set_wifi_status_sequence(const mock_wl_status_t *statuses, int length);
void mock_hal_set_wifi_ip(const char *ip);
void mock_hal_set_wifi_rssi(int rssi);

// Lấy thông tin đã ghi vào HAL (để kiểm tra xem ESP có bật Buzzer/GPIO output đúng không)
int mock_hal_get_last_gpio_write(int pin);

#ifdef __cplusplus
}
#endif

#endif // MOCK_ESP_HAL_H
