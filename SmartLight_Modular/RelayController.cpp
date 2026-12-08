#include <Arduino.h>

#include "RelayController.h"
#include "AppState.h"
#include "Config.h"
#include "RadarSensor.h"

namespace RelayController {

void begin() {
  pinMode(Config::RELAY_PIN, OUTPUT);

  // Tắt relay ngay khi khởi động.
  if (Config::RELAY_ACTIVE_LOW) {
    digitalWrite(Config::RELAY_PIN, HIGH);
  } else {
    digitalWrite(Config::RELAY_PIN, LOW);
  }

  AppState::output.relayOn = false;
}

void set(bool on) {
  if (AppState::output.relayOn == on) {
    return;
  }

  AppState::output.relayOn = on;

  if (Config::RELAY_ACTIVE_LOW) {
    digitalWrite(
      Config::RELAY_PIN,
      on ? LOW : HIGH
    );
  } else {
    digitalWrite(
      Config::RELAY_PIN,
      on ? HIGH : LOW
    );
  }

  Serial.print("Relay: ");
  Serial.println(on ? "BAT" : "TAT");
}

void update() {
  using namespace AppState;

  // Chế độ thủ công: chỉ nhận trạng thái từ nút Bật/Tắt thủ công.
  if (settings.controlMode == ControlMode::MANUAL) {
    if (
      settings.manualTimeoutMs > 0 &&
      millis() - settings.manualModeStartMs >=
      settings.manualTimeoutMs
    ) {
      settings.controlMode = ControlMode::AUTO;
      settings.manualRelayOn = false;
    } else {
      set(settings.manualRelayOn);
      return;
    }
  }

  // Mất radar: relay phải trở về trạng thái an toàn.
  if (!RadarSensor::online()) {
    detection.presence = false;
    set(false);
    return;
  }

  // Chế độ tự động dùng đư     ờng nền radar hiện tại.
  // Trong lúc thu phòng trống hoặc chưa có nền: luôn tắt.
  if (baseline.collecting || !baseline.ready) {
    set(false);
    return;
  }

  bool shouldTurnOn =
    detection.presence &&
    (
      !settings.lightSensorEnabled ||
      light.darkEnough
    );

  set(shouldTurnOn);
}

}  // namespace RelayController
