#ifndef ALARM_LOGIC_H
#define ALARM_LOGIC_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ALARM_STATE_NORMAL = 0,
    ALARM_STATE_GAS_WARNING,
    ALARM_STATE_FLAME_WARNING,
    ALARM_STATE_FIRE_ALARM
} alarm_state_t;

// Đánh giá trạng thái hệ thống từ kết quả 2 cảm biến
alarm_state_t alarm_evaluate_state(bool gasDetected, bool flameDetected);

// Lấy chuỗi mô tả trạng thái
const char* alarm_get_state_str(alarm_state_t state);

// Kiểm tra xem buzzer có cần kêu hay không
bool alarm_should_activate_buzzer(alarm_state_t state);

#ifdef __cplusplus
}
#endif

#endif // ALARM_LOGIC_H
