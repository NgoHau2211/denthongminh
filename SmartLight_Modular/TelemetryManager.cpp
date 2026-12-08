#include <Arduino.h>
#include "src/ArduinoMqttClient.h"
#include <WiFi.h>
#include <time.h>

#include "TelemetryManager.h"
#include "AppState.h"
#include "BaselineManager.h"
#include "Config.h"
#include "NetworkManager.h"
#include "RadarSensor.h"
#include "RelayController.h"
#include "Storage.h"

namespace {

WiFiClient networkClient;
MqttClient mqttClient(networkClient);
String baseTopic;
uint32_t lastPublishMs = 0;
uint32_t lastReconnectMs = 0;
bool lastPresence = false;
bool lastRelay = false;

String readMessage() {
  String payload;
  while (mqttClient.available()) {
    payload += static_cast<char>(mqttClient.read());
  }
  return payload;
}

String jsonString(
  const String& json,
  const String& key
) {
  String marker = "\"" + key + "\":\"";
  int start = json.indexOf(marker);
  if (start < 0) {
    return "";
  }
  start += marker.length();
  int end = json.indexOf('"', start);
  return end < 0 ? "" : json.substring(start, end);
}

bool jsonNumber(
  const String& json,
  const String& key,
  float& value
) {
  String marker = "\"" + key + "\":";
  int start = json.indexOf(marker);
  if (start < 0) {
    return false;
  }
  start += marker.length();
  int end = start;
  while (
    end < static_cast<int>(json.length()) &&
    (
      isDigit(json[end]) ||
      json[end] == '-' ||
      json[end] == '.'
    )
  ) {
    end++;
  }
  if (end == start) {
    return false;
  }
  value = json.substring(start, end).toFloat();
  return true;
}

bool jsonBool(
  const String& json,
  const String& key,
  bool& value
) {
  String marker = "\"" + key + "\":";
  int start = json.indexOf(marker);
  if (start < 0) {
    return false;
  }

  start += marker.length();
  while (
    start < static_cast<int>(json.length()) &&
    isWhitespace(json[start])
  ) {
    start++;
  }

  if (json.startsWith("true", start)) {
    value = true;
    return true;
  }
  if (json.startsWith("false", start)) {
    value = false;
    return true;
  }
  if (json[start] == '1') {
    value = true;
    return true;
  }
  if (json[start] == '0') {
    value = false;
    return true;
  }
  return false;
}

void publish(
  const String& topic,
  const String& payload,
  bool retained = false
) {
  if (!mqttClient.connected()) {
    return;
  }
  mqttClient.beginMessage(
    topic,
    payload.length(),
    retained,
    1
  );
  mqttClient.print(payload);
  mqttClient.endMessage();
}

void publishAck(
  const String& commandId,
  bool ok,
  const String& message
) {
  String payload =
    "{\"device_id\":\"" +
    SmartLightNetwork::deviceId() +
    "\",\"command_id\":\"" +
    commandId +
    "\",\"ok\":" +
    String(ok ? "true" : "false") +
    ",\"message\":\"" +
    message +
    "\"}";
  publish(baseTopic + "/ack", payload);
}

void handleCommand(int messageSize) {
  (void)messageSize;
  String payload = readMessage();
  String commandId =
    jsonString(payload, "command_id");
  String mode = jsonString(payload, "mode");
  String relay = jsonString(payload, "relay");
  String baseline = jsonString(payload, "baseline");
  bool changed = false;

  if (baseline == "start") {
    if (
      !RadarSensor::engineeringActive() ||
      AppState::detection.presence
    ) {
      publishAck(
        commandId,
        false,
        "Room is not empty or radar is offline"
      );
      return;
    }
    float seconds = 60.0f;
    jsonNumber(payload, "seconds", seconds);
    BaselineManager::start(
      static_cast<uint32_t>(
        constrain(seconds, 10.0f, 60.0f)
      )
    );
    publishAck(commandId, true, "Baseline started");
    return;
  } else if (baseline == "cancel") {
    BaselineManager::cancel(
      "Da dung phien thu nen tu Raspberry Pi"
    );
    publishAck(commandId, true, "Baseline cancelled");
    return;
  } else if (baseline == "clear") {
    BaselineManager::clear();
    publishAck(commandId, true, "Baseline cleared");
    return;
  }

  uint8_t previousMaxGate =
    AppState::settings.maxRadarGate;
  uint32_t previousDelayMs =
    AppState::settings.noPersonDelayMs;
  bool radarConfigChanged = false;

  if (mode == "auto") {
    AppState::settings.controlMode =
      ControlMode::AUTO;
    changed = true;
  } else if (mode == "manual") {
    AppState::settings.manualRelayOn =
      AppState::output.relayOn;
    AppState::settings.manualModeStartMs =
      millis();
    AppState::settings.controlMode =
      ControlMode::MANUAL;
    changed = true;
  }

  if (
    relay.length() > 0 &&
    AppState::settings.controlMode ==
      ControlMode::MANUAL
  ) {
    if (relay == "on" || relay == "off") {
      AppState::settings.manualRelayOn =
        relay == "on";
      changed = true;
    }
  }

  float value = 0.0f;
  if (jsonNumber(payload, "light_low", value)) {
    AppState::settings.lightThreshold =
      constrain(value, 0.0f, 99.0f);
    changed = true;
  }
  if (jsonNumber(payload, "light_high", value)) {
    AppState::settings.lightOffThreshold =
      constrain(
        value,
        AppState::settings.lightThreshold + 1.0f,
        100.0f
      );
    changed = true;
  }
  if (jsonNumber(payload, "radar_threshold", value)) {
    AppState::settings.radarThreshold =
      static_cast<uint8_t>(
        constrain(value, 1.0f, 100.0f)
      );
    changed = true;
  }
  if (jsonNumber(payload, "max_gate", value)) {
    AppState::settings.maxRadarGate =
      static_cast<uint8_t>(
        constrain(
          value,
          2.0f,
          static_cast<float>(
            Config::GATE_COUNT - 1
          )
        )
      );
    radarConfigChanged = true;
    changed = true;
  }
  if (jsonNumber(payload, "delay_seconds", value)) {
    AppState::settings.noPersonDelayMs =
      static_cast<uint32_t>(
        constrain(value, 5.0f, 3600.0f) *
        1000.0f
      );
    radarConfigChanged = true;
    changed = true;
  }

  bool enabled = false;
  if (jsonBool(payload, "ldr_enabled", enabled)) {
    AppState::settings.lightSensorEnabled = enabled;
    if (!enabled) {
      AppState::light.raw = 0;
      AppState::light.percent = 0.0f;
      AppState::light.darkEnough = true;
    }
    changed = true;
  }

  if (!changed) {
    publishAck(
      commandId,
      false,
      "No valid setting found"
    );
    return;
  }

  if (
    radarConfigChanged &&
    !RadarSensor::configureRange(
      AppState::settings.maxRadarGate,
      static_cast<uint16_t>(
        AppState::settings.noPersonDelayMs /
        1000UL
      )
    )
  ) {
    AppState::settings.maxRadarGate =
      previousMaxGate;
    AppState::settings.noPersonDelayMs =
      previousDelayMs;
    RadarSensor::configureRange(
      previousMaxGate,
      static_cast<uint16_t>(
        previousDelayMs / 1000UL
      )
    );
    publishAck(
      commandId,
      false,
      "Radar rejected range configuration"
    );
    return;
  }

  Storage::save();
  RelayController::update();
  publishAck(commandId, true, "Applied");
}

String statusPayload() {
  using namespace AppState;
  time_t now = time(nullptr);
  uint32_t timestamp =
    now > 1700000000
      ? static_cast<uint32_t>(now)
      : 0;

  String json;
  json.reserve(900);
  json += "{\"device_id\":\"";
  json += SmartLightNetwork::deviceId();
  json += "\",\"ts\":";
  json += String(timestamp);
  json += ",\"uptime_ms\":";
  json += String(millis());
  json += ",\"brightness_pct\":";
  json += String(light.percent, 1);
  json += ",\"light_raw\":";
  json += String(light.raw);
  json += ",\"ldr_enabled\":";
  json += settings.lightSensorEnabled
    ? "true" : "false";
  json += ",\"light_low\":";
  json += String(settings.lightThreshold, 1);
  json += ",\"light_high\":";
  json += String(settings.lightOffThreshold, 1);
  json += ",\"radar_threshold\":";
  json += String(settings.radarThreshold);
  json += ",\"max_gate\":";
  json += String(settings.maxRadarGate);
  json += ",\"delay_seconds\":";
  json += String(
    settings.noPersonDelayMs / 1000UL
  );
  json += ",\"presence\":";
  json += detection.presence ? "true" : "false";
  json += ",\"moving_energy\":";
  json += String(radar.movingEnergy);
  json += ",\"static_energy\":";
  json += String(radar.stationaryEnergy);
  json += ",\"moving_distance_cm\":";
  json += String(radar.movingDistanceCm);
  json += ",\"static_distance_cm\":";
  json += String(radar.stationaryDistanceCm);
  json += ",\"lamp\":";
  json += output.relayOn ? "true" : "false";
  json += ",\"mode\":\"";
  json += settings.controlMode ==
      ControlMode::MANUAL
    ? "manual" : "auto";
  json += "\",\"radar_online\":";
  json += RadarSensor::online()
    ? "true" : "false";
  json += ",\"rssi\":";
  json += String(SmartLightNetwork::rssi());
  json += ",\"baseline_ready\":";
  json += baseline.ready ? "true" : "false";
  json += ",\"baseline_collecting\":";
  json += baseline.collecting ? "true" : "false";
  json += ",\"baseline_progress_pct\":";
  if (baseline.collecting && baseline.durationMs > 0) {
    json += String(
      min(
        100.0f,
        static_cast<float>(
          millis() - baseline.startMs
        ) * 100.0f /
        static_cast<float>(baseline.durationMs)
      ),
      1
    );
  } else {
    json += baseline.ready ? "100.0" : "0.0";
  }
  json += ",\"baseline_message\":\"";
  json += baseline.message;
  json += "\"";
  json += ",\"moving_gates\":[";
  for (uint8_t gate = 0; gate < Config::GATE_COUNT; gate++) {
    if (gate > 0) json += ",";
    json += String(radar.movingGate[gate]);
  }
  json += "],\"stationary_gates\":[";
  for (uint8_t gate = 0; gate < Config::GATE_COUNT; gate++) {
    if (gate > 0) json += ",";
    json += String(radar.stationaryGate[gate]);
  }
  json += "],\"baseline_moving_gates\":[";
  for (uint8_t gate = 0; gate < Config::GATE_COUNT; gate++) {
    if (gate > 0) json += ",";
    json += String(baseline.moving[gate]);
  }
  json += "],\"baseline_stationary_gates\":[";
  for (uint8_t gate = 0; gate < Config::GATE_COUNT; gate++) {
    if (gate > 0) json += ",";
    json += String(baseline.stationary[gate]);
  }
  json += "]";
  json += "}";
  return json;
}

bool connectBroker() {
  if (
    !Config::MQTT_ENABLED ||
    !SmartLightNetwork::connected()
  ) {
    return false;
  }

  mqttClient.setId(SmartLightNetwork::deviceId());
  mqttClient.setCleanSession(true);
  mqttClient.setKeepAliveInterval(20000UL);

  if (strlen(Config::MQTT_USERNAME) > 0) {
    mqttClient.setUsernamePassword(
      Config::MQTT_USERNAME,
      Config::MQTT_PASSWORD
    );
  }

  // Last Will: nếu ESP32 bị rút nguồn đột ngột, Broker tự động phát "offline"
  mqttClient.beginWill(baseTopic + "/availability", false, 1);
  mqttClient.print("offline");
  mqttClient.endWill();

  if (
    !mqttClient.connect(
      Config::MQTT_HOST,
      Config::MQTT_PORT
    )
  ) {
    return false;
  }

  mqttClient.subscribe(baseTopic + "/command", 1);
  publish(
    baseTopic + "/availability",
    "online",
    false
  );
  return true;
}

}  // namespace

namespace TelemetryManager {

void begin() {
  baseTopic =
    "smartlight/" +
    SmartLightNetwork::deviceId();
  mqttClient.onMessage(handleCommand);
}

void update() {
  if (!Config::MQTT_ENABLED) {
    return;
  }

  if (!mqttClient.connected()) {
    if (
      millis() - lastReconnectMs >=
      Config::MQTT_RECONNECT_INTERVAL_MS
    ) {
      lastReconnectMs = millis();
      connectBroker();
    }
    return;
  }

  mqttClient.poll();
  bool stateChanged =
    lastPresence != AppState::detection.presence ||
    lastRelay != AppState::output.relayOn;

  if (
    stateChanged ||
    millis() - lastPublishMs >=
      Config::TELEMETRY_INTERVAL_MS
  ) {
    lastPublishMs = millis();
    lastPresence = AppState::detection.presence;
    lastRelay = AppState::output.relayOn;
    publish(baseTopic + "/status", statusPayload());
  }
}

bool connected() {
  return
    Config::MQTT_ENABLED &&
    mqttClient.connected();
}

}  // namespace TelemetryManager
