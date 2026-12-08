#ifndef BASELINE_MANAGER_H
#define BASELINE_MANAGER_H

#include <Arduino.h>

namespace BaselineManager {

void start(uint32_t seconds);
void cancel(const String &reason);
void clear();
void update();

// RadarSensor gọi hàm này sau mỗi khung Engineering hợp lệ.
void processEngineeringSample();

} // namespace BaselineManager

#endif
