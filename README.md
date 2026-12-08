# SmartLight Dashboard for Raspberry Pi 4

## Dependencies

Raspberry Pi OS 64-bit, CMake 3.21+, Qt 6 modules:
Core, Widgets, SQL and Charts. The app uses libmosquitto and the
Mosquitto broker for MQTT.

## Build

```bash
sudo apt install cmake ninja-build qt6-base-dev qt6-charts-dev \
  libqt6sql6-sqlite libmosquitto-dev mosquitto mosquitto-clients
cmake -S . -B build -G Ninja
cmake --build build
cp config.example.ini build/config.ini
./build/smartlight-dashboard
```

Set the same Wi-Fi/MQTT broker in `Config.h` on ESP32 and `config.ini`
on Raspberry Pi. MQTT topics:

- `smartlight/<device_id>/status`
- `smartlight/<device_id>/command`
- `smartlight/<device_id>/ack`
- `smartlight/<device_id>/availability`
