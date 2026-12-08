#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

#define HIGH 1
#define LOW 0

// Khai báo struct chuẩn C++ tương thích hoàn toàn Arduino IDE preprocessor
struct GasSensor {
    int pin;
    int activeLevel;
    int confirmCount;
    int currentRaw;
    int currentCount;
    bool isDetected;

    void init(int p, int active, int confirm) {
        pin = p;
        activeLevel = active;
        confirmCount = confirm;
        currentRaw = LOW;
        currentCount = 0;
        isDetected = false;
    }

    void update(int rawInput) {
        currentRaw = rawInput;
        if (currentRaw == activeLevel) {
            if (currentCount < confirmCount) currentCount++;
        } else {
            currentCount = 0;
        }
        isDetected = (currentCount >= confirmCount);
    }
};

struct FlameSensor {
    int pin;
    int activeLevel;
    int confirmCount;
    int currentRaw;
    int currentCount;
    bool isDetected;

    void init(int p, int active, int confirm) {
        pin = p;
        activeLevel = active;
        confirmCount = confirm;
        currentRaw = LOW;
        currentCount = 0;
        isDetected = false;
    }

    void update(int rawInput) {
        currentRaw = rawInput;
        if (currentRaw == activeLevel) {
            if (currentCount < confirmCount) currentCount++;
        } else {
            currentCount = 0;
        }
        isDetected = (currentCount >= confirmCount);
    }
};

enum AlarmState {
    ALARM_NORMAL = 0,
    ALARM_GAS_WARNING,
    ALARM_FLAME_WARNING,
    ALARM_FIRE_CRITICAL
};

AlarmState evaluateAlarm(bool gas, bool flame) {
    if (gas && flame) return ALARM_FIRE_CRITICAL;
    if (gas) return ALARM_GAS_WARNING;
    if (flame) return ALARM_FLAME_WARNING;
    return ALARM_NORMAL;
}

enum WifiState {
    WIFI_DISCONNECTED = 0,
    WIFI_CONNECTING,
    WIFI_CONNECTED,
    WIFI_TIMEOUT,
    WIFI_AUTH_ERROR
};

struct WifiManager {
    int maxAttempts;
    int currentAttempt;
    WifiState state;
    unsigned long lastAttemptTime;
    unsigned long retryInterval;

    void init(int maxTry, unsigned long retryMs) {
        maxAttempts = maxTry;
        currentAttempt = 0;
        state = WIFI_DISCONNECTED;
        lastAttemptTime = 0;
        retryInterval = retryMs;
    }

    void connect() {
        state = WIFI_CONNECTING;
        currentAttempt = 0;
    }

    bool step(int mockStatus, unsigned long nowMs) {
        if (state == WIFI_CONNECTING) {
            currentAttempt++;
            if (mockStatus == 3) { // WL_CONNECTED
                state = WIFI_CONNECTED;
                return true;
            } else if (mockStatus == 4) { // WL_CONNECT_FAILED
                state = WIFI_AUTH_ERROR;
                lastAttemptTime = nowMs;
            } else if (currentAttempt >= maxAttempts) {
                state = WIFI_TIMEOUT;
                lastAttemptTime = nowMs;
            }
        } else if (state == WIFI_CONNECTED) {
            if (mockStatus != 3) {
                state = WIFI_DISCONNECTED;
                lastAttemptTime = nowMs;
            }
        } else if (state == WIFI_TIMEOUT || state == WIFI_AUTH_ERROR || state == WIFI_DISCONNECTED) {
            if (nowMs - lastAttemptTime >= retryInterval) {
                connect();
            }
        }
        return false;
    }
};

int main() {
    printf("Compiled successfully!\n");
    return 0;
}
