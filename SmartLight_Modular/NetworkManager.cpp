#include <Arduino.h>
#include <WiFi.h>
#include <string.h>
#include <time.h>

#include "NetworkManager.h"
#include "Config.h"

namespace {

bool stationConfigured = false;
bool accessPointRunning = false;
uint32_t lastReconnectMs = 0;
bool timeConfigured = false;

void configureClock() {
  if (timeConfigured) {
    return;
  }

  configTime(
    7 * 3600,
    0,
    "pool.ntp.org",
    "time.google.com"
  );
  timeConfigured = true;
}

void startAccessPoint() {
  if (accessPointRunning) {
    return;
  }

  WiFi.mode(
    stationConfigured ? WIFI_AP_STA : WIFI_AP
  );
  WiFi.softAP(
    Config::AP_SSID,
    Config::AP_PASSWORD
  );
  accessPointRunning = true;

  Serial.println("ESP32 dang tao diem phat.");
  Serial.print("Wi-Fi: ");
  Serial.println(Config::AP_SSID);
  Serial.print("Mat khau: ");
  Serial.println(Config::AP_PASSWORD);
  Serial.print("IP (AP): ");
  Serial.println(WiFi.softAPIP());
}

void connectStation() {
  WiFi.mode(
    accessPointRunning ? WIFI_AP_STA : WIFI_STA
  );
  WiFi.begin(
    Config::WIFI_SSID,
    Config::WIFI_PASSWORD
  );
  lastReconnectMs = millis();
}

}  // namespace

namespace SmartLightNetwork {

void begin() {
  stationConfigured =
    strcmp(Config::WIFI_SSID, "TEN_WIFI") != 0 &&
    strlen(Config::WIFI_SSID) > 0;

  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);

  if (stationConfigured) {
    connectStation();

    Serial.print("Dang ket noi Wi-Fi");

    uint32_t startMs = millis();

    while (
      WiFi.status() != WL_CONNECTED &&
      millis() - startMs < 15000
    ) {
      delay(500);
      Serial.print(".");
    }

    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
      configureClock();
      Serial.print("IP: ");
      Serial.println(WiFi.localIP());
      return;
    }
  }

  startAccessPoint();
}

void update() {
  if (!stationConfigured) {
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    configureClock();
    if (accessPointRunning) {
      WiFi.softAPdisconnect(false);
      accessPointRunning = false;
      WiFi.mode(WIFI_STA);
      Serial.print("Wi-Fi da phuc hoi. IP: ");
      Serial.println(WiFi.localIP());
    }
    return;
  }

  startAccessPoint();

  if (
    millis() - lastReconnectMs >=
    Config::WIFI_RECONNECT_INTERVAL_MS
  ) {
    Serial.println("Dang ket noi lai Wi-Fi...");
    WiFi.disconnect(false);
    connectStation();
  }
}

bool connected() {
  return WiFi.status() == WL_CONNECTED;
}

IPAddress address() {
  if (!connected() && accessPointRunning) {
    return WiFi.softAPIP();
  }

  return WiFi.localIP();
}

String deviceId() {
  uint64_t chipId = ESP.getEfuseMac();
  char id[24];
  snprintf(
    id,
    sizeof(id),
    "esp32-light-%08lX",
    static_cast<unsigned long>(chipId)
  );
  return String(id);
}

int32_t rssi() {
  return connected() ? WiFi.RSSI() : 0;
}

}  // namespace SmartLightNetwork
