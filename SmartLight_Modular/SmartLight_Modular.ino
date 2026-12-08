#include "AppState.h"
#include "BaselineManager.h"
#include "LightSensor.h"
#include "NetworkManager.h"
#include "RadarSensor.h"
#include "RelayController.h"
#include "Storage.h"
#include "TelemetryManager.h"

void printStatus() {
  static uint32_t lastPrintMs = 0;

  if (millis() - lastPrintMs < 1000) {
    return;
  }

  lastPrintMs = millis();

  Serial.print("LDR ADC: ");
  Serial.print(AppState::light.raw);

  Serial.print(" | Do sang: ");
  Serial.print(AppState::light.percent, 1);
  Serial.print("%");

  Serial.print(" | Radar: ");
  Serial.print(AppState::detection.score);
  Serial.print("/");
  Serial.print(AppState::settings.radarThreshold);

  Serial.print(" | Nguoi: ");
  Serial.print(
    AppState::detection.presence
      ? "CO"
      : "KHONG"
  );

  Serial.print(" | Relay: ");
  Serial.println(
    AppState::output.relayOn
      ? "BAT"
      : "TAT"
  );
}

void setup() {
  Serial.begin(115200);
  delay(500);

  RelayController::begin();
  LightSensor::begin();

  Storage::begin();
  Storage::load();

  RadarSensor::begin();
  SmartLightNetwork::begin();
  Serial.print("Device ID: ");
  Serial.println(SmartLightNetwork::deviceId());
  TelemetryManager::begin();

  Serial.println("He thong san sang.");
}

void loop() {
  RadarSensor::update();
  SmartLightNetwork::update();
  LightSensor::update();
  BaselineManager::update();
  RelayController::update();
  TelemetryManager::update();

  printStatus();
  delay(2);
}
