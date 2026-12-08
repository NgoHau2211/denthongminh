#include <Arduino.h>

#include "LightSensor.h"
#include "AppState.h"
#include "Config.h"

namespace {

int readAverage() {
  constexpr int SAMPLE_COUNT = 20;
  uint32_t total = 0;

  for (int i = 0; i < SAMPLE_COUNT; i++) {
    total += analogRead(Config::LDR_PIN);
    delayMicroseconds(300);
  }

  return static_cast<int>(total / SAMPLE_COUNT);
}

float toPercent(int adc) {
  if (Config::ADC_BRIGHT == Config::ADC_DARK) {
    return 0.0f;
  }

  float percent =
    static_cast<float>(adc - Config::ADC_DARK) * 100.0f /
    static_cast<float>(
      Config::ADC_BRIGHT - Config::ADC_DARK
    );

  return constrain(percent, 0.0f, 100.0f);
}

}  // namespace

namespace LightSensor {

void begin() {
  analogReadResolution(12);
  analogSetPinAttenuation(
    Config::LDR_PIN,
    ADC_11db
  );
}

void update() {
  using namespace AppState;

  if (!settings.lightSensorEnabled) {
    light.raw = 0;
    light.percent = 0.0f;
    light.darkEnough = true;
    return;
  }

  if (
    millis() - light.lastReadMs <
    Config::LDR_READ_INTERVAL_MS
  ) {
    return;
  }

  light.lastReadMs = millis();
  light.raw = readAverage();
  light.percent = toPercent(light.raw);

  // Hai ngưỡng tạo vùng hysteresis để relay không rung
  // khi ánh sáng dao động quanh điểm chuyển trạng thái.
  if (light.percent <= settings.lightThreshold) {
    light.darkEnough = true;
  } else if (
    light.percent >= settings.lightOffThreshold
  ) {
    light.darkEnough = false;
  }
}

}  // namespace LightSensor
