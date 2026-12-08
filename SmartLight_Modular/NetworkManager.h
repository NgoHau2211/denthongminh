#ifndef NETWORK_MANAGER_H
#define NETWORK_MANAGER_H

#include <Arduino.h>

namespace SmartLightNetwork {

void begin();
void update();
bool connected();
IPAddress address();
String deviceId();
int32_t rssi();

}  // namespace SmartLightNetwork

#endif
