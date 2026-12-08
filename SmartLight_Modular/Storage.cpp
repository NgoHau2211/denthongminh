#include <Arduino.h>
#include <Preferences.h>

#include "Storage.h"
#include "AppState.h"
#include "Config.h"

namespace {

Preferences preferences;

}  // namespace

namespace Storage {

void begin() {
  preferences.begin("smartlight", false);
}

void load() {
  using namespace AppState;

  settings.radarThreshold = preferences.getUChar(
    "radarTh",
    Config::DEFAULT_RADAR_THRESHOLD
  );

  settings.maxRadarGate = constrain(
    preferences.getUChar(
      "maxGate",
      Config::DEFAULT_MAX_RADAR_GATE
    ),
    static_cast<uint8_t>(2),
    static_cast<uint8_t>(Config::GATE_COUNT - 1)
  );

  settings.lightThreshold = preferences.getFloat(
    "lightTh",
    Config::DEFAULT_LIGHT_THRESHOLD
  );

  settings.lightOffThreshold = preferences.getFloat(
    "lightHi",
    Config::DEFAULT_LIGHT_OFF_THRESHOLD
  );

  settings.lightThreshold = constrain(
    settings.lightThreshold,
    0.0f,
    99.0f
  );

  settings.lightOffThreshold = constrain(
    settings.lightOffThreshold,
    settings.lightThreshold + 1.0f,
    100.0f
  );

  settings.lightSensorEnabled = preferences.getBool(
    "ldrOn",
    Config::DEFAULT_LIGHT_SENSOR_ENABLED
  );

  uint32_t delaySeconds = preferences.getUInt(
    "offSec",
    Config::DEFAULT_NO_PERSON_DELAY_MS / 1000UL
  );

  delaySeconds = constrain(delaySeconds, 5UL, 3600UL);
  settings.noPersonDelayMs = delaySeconds * 1000UL;

  uint32_t manualTimeoutSeconds = preferences.getUInt(
    "manualSec",
    Config::DEFAULT_MANUAL_TIMEOUT_MS / 1000UL
  );

  manualTimeoutSeconds = constrain(
    manualTimeoutSeconds,
    0UL,
    3600UL
  );
  settings.manualTimeoutMs =
    manualTimeoutSeconds * 1000UL;

  baseline.ready = preferences.getBool("baseReady", false);

  bool movingOk =
    preferences.getBytesLength("baseMove") ==
    sizeof(baseline.moving);

  bool stationaryOk =
    preferences.getBytesLength("baseStat") ==
    sizeof(baseline.stationary);

  if (baseline.ready && movingOk && stationaryOk) {
    preferences.getBytes(
      "baseMove",
      baseline.moving,
      sizeof(baseline.moving)
    );

    preferences.getBytes(
      "baseStat",
      baseline.stationary,
      sizeof(baseline.stationary)
    );

    baseline.message = "Da nap duong nen tu bo nho ESP32";
  } else {
    baseline.ready = false;
    baseline.message = "Chua co duong nen";
  }
}

void save() {
  using namespace AppState;

  preferences.putUChar(
    "radarTh",
    settings.radarThreshold
  );

  preferences.putUChar(
    "maxGate",
    settings.maxRadarGate
  );

  preferences.putFloat(
    "lightTh",
    settings.lightThreshold
  );

  preferences.putFloat(
    "lightHi",
    settings.lightOffThreshold
  );

  preferences.putBool(
    "ldrOn",
    settings.lightSensorEnabled
  );

  preferences.putUInt(
    "offSec",
    settings.noPersonDelayMs / 1000UL
  );

  preferences.putUInt(
    "manualSec",
    settings.manualTimeoutMs / 1000UL
  );

  preferences.putBool(
    "baseReady",
    baseline.ready
  );

  if (baseline.ready) {
    preferences.putBytes(
      "baseMove",
      baseline.moving,
      sizeof(baseline.moving)
    );

    preferences.putBytes(
      "baseStat",
      baseline.stationary,
      sizeof(baseline.stationary)
    );
  }
}

void clearBaseline() {
  preferences.putBool("baseReady", false);
  preferences.remove("baseMove");
  preferences.remove("baseStat");
}

}  // namespace Storage
