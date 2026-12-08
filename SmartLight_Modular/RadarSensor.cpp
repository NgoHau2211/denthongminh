#include <Arduino.h>
#include <string.h>

#include "RadarSensor.h"
#include "AppState.h"
#include "BaselineManager.h"
#include "Config.h"

namespace {

HardwareSerial radarSerial(2);

constexpr size_t BUFFER_SIZE = 256;
uint8_t buffer[BUFFER_SIZE];
size_t bufferLength = 0;

uint32_t lastEngineeringRetryMs = 0;

const uint8_t CMD_ENABLE_CONFIG[] = {
  0xFD, 0xFC, 0xFB, 0xFA,
  0x04, 0x00,
  0xFF, 0x00, 0x01, 0x00,
  0x04, 0x03, 0x02, 0x01
};

const uint8_t CMD_ENABLE_ENGINEERING[] = {
  0xFD, 0xFC, 0xFB, 0xFA,
  0x02, 0x00,
  0x62, 0x00,
  0x04, 0x03, 0x02, 0x01
};

const uint8_t CMD_END_CONFIG[] = {
  0xFD, 0xFC, 0xFB, 0xFA,
  0x02, 0x00,
  0xFE, 0x00,
  0x04, 0x03, 0x02, 0x01
};

bool isHeader(const uint8_t* data) {
  return data[0] == 0xF4 &&
         data[1] == 0xF3 &&
         data[2] == 0xF2 &&
         data[3] == 0xF1;
}

bool isFooter(const uint8_t* data) {
  return data[0] == 0xF8 &&
         data[1] == 0xF7 &&
         data[2] == 0xF6 &&
         data[3] == 0xF5;
}

void removeBytes(size_t count) {
  if (count >= bufferLength) {
    bufferLength = 0;
    return;
  }

  memmove(
    buffer,
    buffer + count,
    bufferLength - count
  );

  bufferLength -= count;
}

void sendCommand(
  const uint8_t* command,
  size_t length
) {
  radarSerial.write(command, length);
  radarSerial.flush();
  delay(150);
}

bool waitForCommandAck(
  uint8_t command,
  uint32_t timeoutMs = 700
) {
  uint8_t ack[80];
  size_t ackLength = 0;
  uint32_t startMs = millis();

  while (millis() - startMs < timeoutMs) {
    while (radarSerial.available()) {
      uint8_t value = radarSerial.read();

      if (ackLength < sizeof(ack)) {
        ack[ackLength++] = value;
      } else {
        ackLength = 0;
      }

      while (ackLength >= 4) {
        if (
          ack[0] == 0xFD &&
          ack[1] == 0xFC &&
          ack[2] == 0xFB &&
          ack[3] == 0xFA
        ) {
          break;
        }

        memmove(ack, ack + 1, --ackLength);
      }

      if (ackLength < 6) {
        continue;
      }

      uint16_t dataLength =
        ack[4] |
        (
          static_cast<uint16_t>(ack[5])
          << 8
        );

      size_t frameLength =
        4 + 2 + dataLength + 4;

      if (
        dataLength < 4 ||
        frameLength > sizeof(ack)
      ) {
        memmove(ack, ack + 1, --ackLength);
        continue;
      }

      if (ackLength < frameLength) {
        continue;
      }

      bool footerOk =
        ack[frameLength - 4] == 0x04 &&
        ack[frameLength - 3] == 0x03 &&
        ack[frameLength - 2] == 0x02 &&
        ack[frameLength - 1] == 0x01;

      bool commandOk =
        ack[6] == command &&
        ack[7] == 0x01;

      bool statusOk =
        ack[8] == 0x00 &&
        ack[9] == 0x00;

      if (footerOk && commandOk) {
        return statusOk;
      }

      memmove(
        ack,
        ack + frameLength,
        ackLength - frameLength
      );
      ackLength -= frameLength;
    }

    delay(1);
  }

  return false;
}

bool sendCommandAndWaitAck(
  const uint8_t* command,
  size_t length,
  uint8_t commandWord
) {
  radarSerial.write(command, length);
  radarSerial.flush();
  return waitForCommandAck(commandWord);
}

void parsePayload(
  const uint8_t* payload,
  uint16_t payloadLength
) {
  using namespace AppState;

  if (
    payloadLength < 13 ||
    payload[1] != 0xAA
  ) {
    return;
  }

  uint8_t dataType = payload[0];

  if (dataType != 0x01 && dataType != 0x02) {
    return;
  }

  radar.targetState = payload[2];

  radar.movingDistanceCm =
    payload[3] |
    (
      static_cast<uint16_t>(payload[4])
      << 8
    );

  radar.movingEnergy = payload[5];

  radar.stationaryDistanceCm =
    payload[6] |
    (
      static_cast<uint16_t>(payload[7])
      << 8
    );

  radar.stationaryEnergy = payload[8];

  radar.detectionDistanceCm =
    payload[9] |
    (
      static_cast<uint16_t>(payload[10])
      << 8
    );

  radar.valid = true;
  radar.lastFrameMs = millis();
  radar.engineeringFrame = false;

  if (dataType != 0x01 || payloadLength < 17) {
    return;
  }

  uint8_t maxMovingGate =
    payload[11] > 8 ? 8 : payload[11];

  uint8_t maxStationaryGate =
    payload[12] > 8 ? 8 : payload[12];

  size_t index = 13;
  size_t movingCount = maxMovingGate + 1;
  size_t stationaryCount = maxStationaryGate + 1;

  size_t requiredLength =
    13 + movingCount + stationaryCount + 4;

  if (payloadLength < requiredLength) {
    return;
  }

  memset(
    radar.movingGate,
    0,
    sizeof(radar.movingGate)
  );

  memset(
    radar.stationaryGate,
    0,
    sizeof(radar.stationaryGate)
  );

  for (
    uint8_t gate = 0;
    gate <= maxMovingGate;
    gate++
  ) {
    radar.movingGate[gate] = payload[index++];
  }

  for (
    uint8_t gate = 0;
    gate <= maxStationaryGate;
    gate++
  ) {
    radar.stationaryGate[gate] =
      payload[index++];
  }

  radar.internalLight = payload[index++];
  radar.outState = payload[index++];

  if (
    payload[index] != 0x55 ||
    payload[index + 1] != 0x00
  ) {
    return;
  }

  radar.engineeringFrame = true;
  radar.lastEngineeringFrameMs = millis();

  BaselineManager::processEngineeringSample();
}

void processBuffer() {
  while (true) {
    if (bufferLength < 6) {
      return;
    }

    size_t headerIndex = bufferLength;

    for (
      size_t i = 0;
      i + 3 < bufferLength;
      i++
    ) {
      if (isHeader(buffer + i)) {
        headerIndex = i;
        break;
      }
    }

    if (headerIndex == bufferLength) {
      if (bufferLength > 3) {
        removeBytes(bufferLength - 3);
      }
      return;
    }

    if (headerIndex > 0) {
      removeBytes(headerIndex);
    }

    if (bufferLength < 6) {
      return;
    }

    uint16_t payloadLength =
      buffer[4] |
      (
        static_cast<uint16_t>(buffer[5])
        << 8
      );

    if (
      payloadLength == 0 ||
      payloadLength > 180
    ) {
      removeBytes(1);
      continue;
    }

    size_t frameLength =
      4 + 2 + payloadLength + 4;

    if (bufferLength < frameLength) {
      return;
    }

    const uint8_t* footer =
      buffer + 6 + payloadLength;

    if (!isFooter(footer)) {
      removeBytes(1);
      continue;
    }

    parsePayload(
      buffer + 6,
      payloadLength
    );

    removeBytes(frameLength);
  }
}

}  // namespace

namespace RadarSensor {

void begin() {
  radarSerial.begin(
    Config::RADAR_BAUD,
    SERIAL_8N1,
    Config::RADAR_RX_PIN,
    Config::RADAR_TX_PIN
  );

  delay(1000);

  bool rangeConfigured = configureRange(
    AppState::settings.maxRadarGate,
    static_cast<uint16_t>(
      AppState::settings.noPersonDelayMs /
      1000UL
    )
  );

  if (!rangeConfigured) {
    delay(300);
    rangeConfigured = configureRange(
      AppState::settings.maxRadarGate,
      static_cast<uint16_t>(
        AppState::settings.noPersonDelayMs /
        1000UL
      )
    );
  }

  if (!rangeConfigured) {
    enableEngineeringMode();
  }
}

void enableEngineeringMode() {
  while (radarSerial.available()) {
    radarSerial.read();
  }

  bufferLength = 0;

  bool configOk = sendCommandAndWaitAck(
    CMD_ENABLE_CONFIG,
    sizeof(CMD_ENABLE_CONFIG),
    0xFF
  );

  bool engineeringOk = sendCommandAndWaitAck(
    CMD_ENABLE_ENGINEERING,
    sizeof(CMD_ENABLE_ENGINEERING),
    0x62
  );

  bool endOk = sendCommandAndWaitAck(
    CMD_END_CONFIG,
    sizeof(CMD_END_CONFIG),
    0xFE
  );

  Serial.println(
    configOk && engineeringOk && endOk
      ? "Engineering Mode: ACK OK"
      : "Engineering Mode: khong nhan du ACK"
  );
}

bool configureRange(
  uint8_t maxGate,
  uint16_t noPersonSeconds
) {
  maxGate = constrain(maxGate, 2, 8);

  uint8_t command[] = {
    0xFD, 0xFC, 0xFB, 0xFA,
    0x14, 0x00,
    0x60, 0x00,
    0x00, 0x00,
    maxGate, 0x00, 0x00, 0x00,
    0x01, 0x00,
    maxGate, 0x00, 0x00, 0x00,
    0x02, 0x00,
    static_cast<uint8_t>(
      noPersonSeconds & 0xFF
    ),
    static_cast<uint8_t>(
      (noPersonSeconds >> 8) & 0xFF
    ),
    0x00, 0x00,
    0x04, 0x03, 0x02, 0x01
  };

  while (radarSerial.available()) {
    radarSerial.read();
  }
  bufferLength = 0;

  bool configOk = sendCommandAndWaitAck(
    CMD_ENABLE_CONFIG,
    sizeof(CMD_ENABLE_CONFIG),
    0xFF
  );

  bool rangeOk =
    configOk &&
    sendCommandAndWaitAck(
      command,
      sizeof(command),
      0x60
    );

  bool engineeringOk =
    rangeOk &&
    sendCommandAndWaitAck(
      CMD_ENABLE_ENGINEERING,
      sizeof(CMD_ENABLE_ENGINEERING),
      0x62
    );

  bool endOk = sendCommandAndWaitAck(
    CMD_END_CONFIG,
    sizeof(CMD_END_CONFIG),
    0xFE
  );

  bool success =
    configOk &&
    rangeOk &&
    engineeringOk &&
    endOk;

  Serial.print("Cau hinh radar Gate ");
  Serial.print(maxGate);
  Serial.print(success ? ": ACK OK" : ": THAT BAI");
  Serial.print(" [config=");
  Serial.print(configOk);
  Serial.print(", range=");
  Serial.print(rangeOk);
  Serial.print(", engineering=");
  Serial.print(engineeringOk);
  Serial.print(", end=");
  Serial.print(endOk);
  Serial.println("]");

  return success;
}

void update() {
  while (radarSerial.available()) {
    uint8_t value = radarSerial.read();

    if (bufferLength < BUFFER_SIZE) {
      buffer[bufferLength++] = value;
    } else {
      bufferLength = 0;
    }
  }

  processBuffer();

  bool engineeringTimedOut =
    millis() -
    AppState::radar.lastEngineeringFrameMs >
    5000;

  if (
    engineeringTimedOut &&
    millis() - lastEngineeringRetryMs >=
    Config::ENGINEERING_RETRY_MS
  ) {
    lastEngineeringRetryMs = millis();
    enableEngineeringMode();
  }
}

bool online() {
  return
    AppState::radar.valid &&
    millis() - AppState::radar.lastFrameMs <
    Config::RADAR_OFFLINE_MS;
}

bool engineeringActive() {
  return
    AppState::radar.engineeringFrame &&
    millis() -
    AppState::radar.lastEngineeringFrameMs <
    Config::RADAR_OFFLINE_MS;
}

}  // namespace RadarSensor
