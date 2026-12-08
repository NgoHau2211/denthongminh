#ifndef RADAR_SENSOR_H
#define RADAR_SENSOR_H

namespace RadarSensor {

void begin();
void update();
void enableEngineeringMode();
bool configureRange(
  uint8_t maxGate,
  uint16_t noPersonSeconds
);

bool online();
bool engineeringActive();

}  // namespace RadarSensor

#endif
