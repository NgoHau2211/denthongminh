#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define HIGH 1
#define LOW 0

// ==============================================================================
// 1. TẦNG MOCK DỮ LIỆU GIẢ (MOCK HAL)
// ==============================================================================

#define MAX_SAMPLES 32

enum MockWifiStatus {
    MOCK_IDLE = 0,
    MOCK_NO_SSID = 1,
    MOCK_CONNECTED = 3,
    MOCK_CONNECT_FAILED = 4,
    MOCK_CONNECTION_LOST = 5,
    MOCK_DISCONNECTED = 6
};

static int mock_gpio_seq[MAX_SAMPLES];
static int mock_gpio_seq_len = 0;
static int mock_gpio_seq_idx = 0;

static MockWifiStatus mock_wifi_seq[MAX_SAMPLES];
static int mock_wifi_seq_len = 0;
static int mock_wifi_seq_idx = 0;
static MockWifiStatus mock_single_wifi_status = MOCK_DISCONNECTED;

void mock_reset(void) {
    mock_gpio_seq_len = 0;
    mock_gpio_seq_idx = 0;
    mock_wifi_seq_len = 0;
    mock_wifi_seq_idx = 0;
    mock_single_wifi_status = MOCK_DISCONNECTED;
}

void mock_set_gpio_sequence(const int *values, int length) {
    mock_gpio_seq_len = (length < MAX_SAMPLES) ? length : MAX_SAMPLES;
    for (int i = 0; i < mock_gpio_seq_len; i++) mock_gpio_seq[i] = values[i];
    mock_gpio_seq_idx = 0;
}

int mock_gpio_read(int pin) {
    (void)pin;
    if (mock_gpio_seq_len > 0) {
        int val = mock_gpio_seq[mock_gpio_seq_idx];
        if (mock_gpio_seq_idx + 1 < mock_gpio_seq_len) mock_gpio_seq_idx++;
        return val;
    }
    return LOW;
}

void mock_set_wifi_sequence(const MockWifiStatus *statuses, int length) {
    mock_wifi_seq_len = (length < MAX_SAMPLES) ? length : MAX_SAMPLES;
    for (int i = 0; i < mock_wifi_seq_len; i++) mock_wifi_seq[i] = statuses[i];
    mock_wifi_seq_idx = 0;
}

void mock_set_wifi_status(MockWifiStatus status) {
    mock_single_wifi_status = status;
    mock_wifi_seq_len = 0;
}

MockWifiStatus mock_wifi_status(void) {
    if (mock_wifi_seq_len > 0) {
        MockWifiStatus s = mock_wifi_seq[mock_wifi_seq_idx];
        if (mock_wifi_seq_idx + 1 < mock_wifi_seq_len) mock_wifi_seq_idx++;
        return s;
    }
    return mock_single_wifi_status;
}

// ==============================================================================
// 2. ĐỊNH NGHĨA CLASS/STRUCT LOGIC NGHIỆP VỤ
// ==============================================================================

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

    void update() {
        currentRaw = mock_gpio_read(pin);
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

    void update() {
        currentRaw = mock_gpio_read(pin);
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

    bool step(unsigned long nowMs) {
        if (state == WIFI_CONNECTING) {
            MockWifiStatus st = mock_wifi_status();
            currentAttempt++;
            if (st == MOCK_CONNECTED) {
                state = WIFI_CONNECTED;
                return true;
            } else if (st == MOCK_CONNECT_FAILED) {
                state = WIFI_AUTH_ERROR;
                lastAttemptTime = nowMs;
            } else if (currentAttempt >= maxAttempts) {
                state = WIFI_TIMEOUT;
                lastAttemptTime = nowMs;
            }
        } else if (state == WIFI_CONNECTED) {
            if (mock_wifi_status() != MOCK_CONNECTED) {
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
    return 0;
}
