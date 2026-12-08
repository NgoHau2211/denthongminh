#ifndef SENSOR_FLAME_H
#define SENSOR_FLAME_H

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
} flame_sensor_t;

// Khởi tạo cảm biến Lửa
void flame_sensor_init(flame_sensor_t *sensor, int pin, int activeLevel, int confirmCount);

// Đọc và cập nhật trạng thái cảm biến qua HAL
void flame_sensor_update(flame_sensor_t *sensor);

// Nạp giá trị mẫu trực tiếp để test logic
void flame_sensor_process_sample(flame_sensor_t *sensor, int rawValue);

// Kiểm tra trạng thái đã phát hiện lửa
bool flame_sensor_is_detected(const flame_sensor_t *sensor);

// Lấy giá trị raw đọc gần nhất
int flame_sensor_get_raw(const flame_sensor_t *sensor);

// Lấy số lần xác nhận liên tiếp hiện tại
int flame_sensor_get_confirm_count(const flame_sensor_t *sensor);

// Đặt lại cảm biến về trạng thái bình thường
void flame_sensor_reset(flame_sensor_t *sensor);

// Đánh giá mức độ nguy hiểm dựa trên độ nhạy cảm biến quang ADC (0 - 4095)
// Giá trị ADC càng thấp (hoặc càng cao tùy mạch thu hồng ngoại) -> Ngọn lửa càng gần
typedef enum {
    FLAME_LEVEL_SAFE = 0,
    FLAME_LEVEL_WARNING = 1,
    FLAME_LEVEL_CRITICAL = 2
} flame_danger_level_t;

flame_danger_level_t flame_sensor_evaluate_analog(int adcRaw, int warningThreshold, int criticalThreshold);

#ifdef __cplusplus
}
#endif

#endif // SENSOR_FLAME_H
