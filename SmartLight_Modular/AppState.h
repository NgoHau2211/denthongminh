#ifndef APP_STATE_H
#define APP_STATE_H

#include <Arduino.h>
#include "Config.h"

struct RadarData {
  bool valid = false;
  bool engineeringFrame = false;

  uint8_t targetState = 0;
  uint16_t movingDistanceCm = 0;
  uint8_t movingEnergy = 0;
  uint16_t stationaryDistanceCm = 0;
  uint8_t stationaryEnergy = 0;
  uint16_t detectionDistanceCm = 0;

  uint8_t movingGate[Config::GATE_COUNT] = {0};
  uint8_t stationaryGate[Config::GATE_COUNT] = {0};

  uint8_t internalLight = 0;
  uint8_t outState = 0;

  uint32_t lastFrameMs = 0;
  uint32_t lastEngineeringFrameMs = 0;
};

struct BaselineData {
  bool ready = false;
  bool collecting = false;

  uint32_t startMs = 0;
  uint32_t durationMs = Config::DEFAULT_BASELINE_DURATION_MS;
  uint32_t sampleCount = 0;

  uint8_t moving[Config::GATE_COUNT] = {0};
  uint8_t stationary[Config::GATE_COUNT] = {0};

  uint32_t sumMoving[Config::GATE_COUNT] = {0};
  uint32_t sumStationary[Config::GATE_COUNT] = {0};
  uint32_t sumSquareMoving[Config::GATE_COUNT] = {0};
  uint32_t sumSquareStationary[Config::GATE_COUNT] = {0};

  String message = "Chua co duong nen";
};

struct DetectionData {
  uint8_t movingDelta[Config::GATE_COUNT] = {0};
  uint8_t stationaryDelta[Config::GATE_COUNT] = {0};

  uint8_t score = 0;
  bool rawDetected = false;
  bool presence = false;

  uint8_t consecutiveHits = 0;
  uint32_t lastPresenceMs = 0;
};

struct LightData {
  int raw = 0;
  float percent = 0.0f;
  bool darkEnough = false;
  uint32_t lastReadMs = 0;
};

enum class ControlMode : uint8_t {
  AUTO = 0,
  MANUAL = 1
};

struct SettingsData {
  uint8_t radarThreshold = Config::DEFAULT_RADAR_THRESHOLD;
  uint8_t maxRadarGate = Config::DEFAULT_MAX_RADAR_GATE;
  float lightThreshold = Config::DEFAULT_LIGHT_THRESHOLD;
  float lightOffThreshold =
    Config::DEFAULT_LIGHT_OFF_THRESHOLD;
  bool lightSensorEnabled =
    Config::DEFAULT_LIGHT_SENSOR_ENABLED;
  uint8_t requiredHits = Config::DEFAULT_REQUIRED_HITS;
  uint32_t noPersonDelayMs = Config::DEFAULT_NO_PERSON_DELAY_MS;
  uint32_t manualTimeoutMs =
    Config::DEFAULT_MANUAL_TIMEOUT_MS;
  uint32_t manualModeStartMs = 0;
  ControlMode controlMode = ControlMode::AUTO;
  bool manualRelayOn = false;
};

struct OutputData {
  bool relayOn = false;
};

namespace AppState {

extern RadarData radar;
extern BaselineData baseline;
extern DetectionData detection;
extern LightData light;
extern SettingsData settings;
extern OutputData output;

}  // namespace AppState

#endif
