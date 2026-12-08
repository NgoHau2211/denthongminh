#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "BaselineManager.h"
#include "AppState.h"
#include "Config.h"
#include "Storage.h"

namespace {

void resetDetection() {
  using namespace AppState;

  detection.score = 0;
  detection.rawDetected = false;
  detection.presence = false;
  detection.consecutiveHits = 0;
  detection.lastPresenceMs = 0;

  memset(
    detection.movingDelta,
    0,
    sizeof(detection.movingDelta)
  );

  memset(
    detection.stationaryDelta,
    0,
    sizeof(detection.stationaryDelta)
  );
}

void resetAccumulator() {
  using namespace AppState;

  baseline.sampleCount = 0;

  memset(
    baseline.sumMoving,
    0,
    sizeof(baseline.sumMoving)
  );

  memset(
    baseline.sumStationary,
    0,
    sizeof(baseline.sumStationary)
  );

  memset(
    baseline.sumSquareMoving,
    0,
    sizeof(baseline.sumSquareMoving)
  );

  memset(
    baseline.sumSquareStationary,
    0,
    sizeof(baseline.sumSquareStationary)
  );
}

uint8_t calculateBaselineValue(
  uint32_t sum,
  uint32_t sumSquare,
  uint32_t sampleCount
) {
  if (sampleCount == 0) {
    return 0;
  }

  float mean =
    static_cast<float>(sum) /
    static_cast<float>(sampleCount);

  float meanSquare =
    static_cast<float>(sumSquare) /
    static_cast<float>(sampleCount);

  float variance = meanSquare - mean * mean;

  if (variance < 0.0f) {
    variance = 0.0f;
  }

  // Nền = trung bình + 2 lần độ lệch chuẩn.
  int value = lroundf(
    mean + 2.0f * sqrtf(variance)
  );

  return static_cast<uint8_t>(
    constrain(value, 0, 100)
  );
}

void addSample() {
  using namespace AppState;

  baseline.sampleCount++;

  for (
    uint8_t gate = 0;
    gate < Config::GATE_COUNT;
    gate++
  ) {
    uint32_t moving = radar.movingGate[gate];
    uint32_t stationary =
      radar.stationaryGate[gate];

    baseline.sumMoving[gate] += moving;
    baseline.sumStationary[gate] += stationary;

    baseline.sumSquareMoving[gate] +=
      moving * moving;

    baseline.sumSquareStationary[gate] +=
      stationary * stationary;
  }
}

void compareWithBaseline() {
  using namespace AppState;

  detection.score = 0;

  for (
    uint8_t gate = 0;
    gate < Config::GATE_COUNT;
    gate++
  ) {
    if (gate > settings.maxRadarGate) {
      detection.movingDelta[gate] = 0;
      detection.stationaryDelta[gate] = 0;
      continue;
    }

    int movingDiff =
      static_cast<int>(radar.movingGate[gate]) -
      static_cast<int>(baseline.moving[gate]);

    int stationaryDiff =
      static_cast<int>(radar.stationaryGate[gate]) -
      static_cast<int>(baseline.stationary[gate]);

    detection.movingDelta[gate] =
      static_cast<uint8_t>(max(0, movingDiff));

    detection.stationaryDelta[gate] =
      static_cast<uint8_t>(max(0, stationaryDiff));

    detection.score = max(
      detection.score,
      detection.movingDelta[gate]
    );

    detection.score = max(
      detection.score,
      detection.stationaryDelta[gate]
    );
  }

  detection.rawDetected =
    detection.score >= settings.radarThreshold;

  if (detection.rawDetected) {
    if (
      detection.consecutiveHits <
      settings.requiredHits
    ) {
      detection.consecutiveHits++;
    }

    if (
      detection.consecutiveHits >=
      settings.requiredHits
    ) {
      detection.presence = true;
      detection.lastPresenceMs = millis();
    }
  } else {
    detection.consecutiveHits = 0;

    if (
      detection.presence &&
      millis() - detection.lastPresenceMs >=
      settings.noPersonDelayMs
    ) {
      detection.presence = false;
    }
  }
}

void finishCollection() {
  using namespace AppState;

  baseline.collecting = false;

  if (baseline.sampleCount < 20) {
    baseline.message =
      "Thu that bai: khong du khung Engineering";
    return;
  }

  for (
    uint8_t gate = 0;
    gate < Config::GATE_COUNT;
    gate++
  ) {
    baseline.moving[gate] =
      calculateBaselineValue(
        baseline.sumMoving[gate],
        baseline.sumSquareMoving[gate],
        baseline.sampleCount
      );

    baseline.stationary[gate] =
      calculateBaselineValue(
        baseline.sumStationary[gate],
        baseline.sumSquareStationary[gate],
        baseline.sampleCount
      );
  }

  baseline.ready = true;
  baseline.message =
    "Da thu " +
    String(baseline.sampleCount) +
    " mau phong trong";

  resetDetection();
  Storage::save();

  Serial.println("Da luu duong nen phong trong");
}

}  // namespace

namespace BaselineManager {

void start(uint32_t seconds) {
  using namespace AppState;

  seconds = constrain(seconds, 10UL, 60UL);

  baseline.collecting = true;
  baseline.startMs = millis();
  baseline.durationMs = seconds * 1000UL;
  baseline.message =
    "Dang thu phong trong trong " +
    String(seconds) +
    " giay";

  resetAccumulator();
  resetDetection();
}

void cancel(const String& reason) {
  using namespace AppState;

  baseline.collecting = false;
  baseline.message = reason;
  resetAccumulator();
  resetDetection();
}

void clear() {
  using namespace AppState;

  baseline.ready = false;
  baseline.collecting = false;
  baseline.message = "Da xoa duong nen";

  memset(
    baseline.moving,
    0,
    sizeof(baseline.moving)
  );

  memset(
    baseline.stationary,
    0,
    sizeof(baseline.stationary)
  );

  resetAccumulator();
  resetDetection();
  Storage::clearBaseline();
}

void update() {
  using namespace AppState;

  if (
    baseline.collecting &&
    millis() - baseline.startMs >=
    baseline.durationMs
  ) {
    finishCollection();
  }
}

void processEngineeringSample() {
  using namespace AppState;

  if (baseline.collecting) {
    // Khi đã có nền cũ, vẫn dùng nền đó để phát hiện người
    // trong lúc thu lại. Không dựa vào targetState thô vì LD2410
    // có thể báo target do phản xạ tĩnh ngay cả khi phòng trống.
    if (baseline.ready) {
      compareWithBaseline();
      if (detection.presence) {
        cancel(
          "Da huy thu nen: phat hien co nguoi"
        );
        return;
      }
    }

    addSample();
  } else if (baseline.ready) {
    compareWithBaseline();
  }
}

}  // namespace BaselineManager
