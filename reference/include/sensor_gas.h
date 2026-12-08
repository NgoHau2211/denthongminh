#ifndef SENSOR_GAS_H
#define SENSOR_GAS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int pin;
    int activeLevel;
    int confirmCount;
    int currentRaw;
    int currentCount;
    bool isDetected;
} gas_sensor_t;

// Khởi tạo cảm biến Gas
void gas_sensor_init(gas_sensor_t *sensor, int pin, int activeLevel, int confirmCount);

// Đọc và cập nhật trạng thái cảm biến (chạy theo chu kỳ)
void gas_sensor_update(gas_sensor_t *sensor);

// Nạp giá trị trực tiếp để test logic xử lý dữ liệu
void gas_sensor_process_sample(gas_sensor_t *sensor, int rawValue);

// Kiểm tra trạng thái đã phát hiện gas (vượt qua đủ số chu kỳ xác nhận)
bool gas_sensor_is_detected(const gas_sensor_t *sensor);

// Lấy giá trị raw đọc gần nhất
int gas_sensor_get_raw(const gas_sensor_t *sensor);

// Lấy số lần xác nhận liên tiếp hiện tại
int gas_sensor_get_confirm_count(const gas_sensor_t *sensor);

// Đặt lại cảm biến về trạng thái ban đầu
void gas_sensor_reset(gas_sensor_t *sensor);

// Tính toán và kiểm tra nồng độ PPM từ giá trị Analog ADC (0 - 4095)
// Trả về true nếu nồng độ vượt quá thresholdPpm
bool gas_sensor_check_ppm_threshold(int adcRaw, float thresholdPpm, float *calculatedPpm);

#ifdef __cplusplus
}
#endif

#endif // SENSOR_GAS_H
