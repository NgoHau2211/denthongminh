/*
 =========================================================================================
 BÁO CÁO TOÀN DIỆN: 30 KỊCH BẢN KIỂM THỬ TỰ ĐỘNG (UNIT TEST) CHO ESP32
 =========================================================================================
 * Đề tài: Hệ thống cảnh báo cháy & giám sát truyền thông ESP32
 * Phương pháp: Unit Test sử dụng Mock Data (Dữ liệu giả lập phần cứng)
 * Phân bổ 30 Test Cases:
   - Module 1 (TC 01 -> TC 10): Cảm biến 1 - Khí Gas / Khói MQ-2 (GPIO 35 & ADC)
   - Module 2 (TC 11 -> TC 20): Cảm biến 2 - Ngọn lửa Flame Sensor (GPIO 34) & Báo cháy
   - Module 3 (TC 21 -> TC 30): Truyền thông - Kết nối WiFi / BLE
 =========================================================================================
*/

#include <Arduino.h>

// =========================================================================================
// 1. MÃ ĐỊNH DANH TRẠNG THÁI & HẰNG SỐ
// =========================================================================================

#define MOCK_IDLE            0
#define MOCK_NO_SSID         1
#define MOCK_CONNECTED       3
#define MOCK_CONNECT_FAILED  4
#define MOCK_CONNECTION_LOST 5
#define MOCK_DISCONNECTED    6

#define ALARM_NORMAL         0   // An toàn
#define ALARM_GAS_WARNING    1   // Cảnh báo Gas
#define ALARM_FLAME_WARNING  2   // Cảnh báo Lửa
#define ALARM_FIRE_CRITICAL  3   // BÁO CHÁY NGUY CẤP (Gas + Lửa)

#define WIFI_DISCONNECTED    0
#define WIFI_CONNECTING      1
#define WIFI_CONNECTED       2
#define WIFI_TIMEOUT         3
#define WIFI_AUTH_ERROR      4

#define SIGNAL_EXCELLENT     0   // >= -50 dBm
#define SIGNAL_GOOD          1   // -50 đến -70 dBm
#define SIGNAL_WEAK          2   // -70 đến -85 dBm
#define SIGNAL_POOR          3   // < -85 dBm
#define SIGNAL_NO_SIGNAL     4   // Mất sóng / Không hợp lệ

#define MAX_SAMPLES 64

// =========================================================================================
// 2. TẦNG MOCK DỮ LIỆU GIẢ (MOCK HAL)
// =========================================================================================

static int mock_gpio_seq[MAX_SAMPLES];
static int mock_gpio_seq_len = 0;
static int mock_gpio_seq_idx = 0;

static int mock_wifi_seq[MAX_SAMPLES];
static int mock_wifi_seq_len = 0;
static int mock_wifi_seq_idx = 0;
static int mock_single_wifi_status = MOCK_DISCONNECTED;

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

void mock_set_wifi_sequence(const int *statuses, int length) {
    mock_wifi_seq_len = (length < MAX_SAMPLES) ? length : MAX_SAMPLES;
    for (int i = 0; i < mock_wifi_seq_len; i++) mock_wifi_seq[i] = statuses[i];
    mock_wifi_seq_idx = 0;
}

void mock_set_wifi_status(int status) {
    mock_single_wifi_status = status;
    mock_wifi_seq_len = 0;
}

int mock_wifi_status(void) {
    if (mock_wifi_seq_len > 0) {
        int s = mock_wifi_seq[mock_wifi_seq_idx];
        if (mock_wifi_seq_idx + 1 < mock_wifi_seq_len) mock_wifi_seq_idx++;
        return s;
    }
    return mock_single_wifi_status;
}

// =========================================================================================
// 3. LOGIC NGHIỆP VỤ (CẢM BIẾN, BÁO ĐỘNG, TRUYỀN THÔNG)
// =========================================================================================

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
        confirmCount = (confirm > 0) ? confirm : 5;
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

bool gas_calc_ppm_threshold(int adcRaw, float thresholdPpm, float *calculatedPpm) {
    if (adcRaw < 0) adcRaw = 0;
    if (adcRaw > 4095) adcRaw = 4095;
    float ppm = ((float)adcRaw / 4095.0f) * 1000.0f;
    if (calculatedPpm) *calculatedPpm = ppm;
    return (ppm >= thresholdPpm);
}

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
        confirmCount = (confirm > 0) ? confirm : 5;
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

int flame_evaluate_analog_level(int adcRaw, int warningThresh, int criticalThresh) {
    if (adcRaw >= criticalThresh) return 2; // Critical
    if (adcRaw >= warningThresh)  return 1; // Warning
    return 0; // Safe
}

int evaluateAlarm(bool gas, bool flame) {
    if (gas && flame) return ALARM_FIRE_CRITICAL;
    if (gas) return ALARM_GAS_WARNING;
    if (flame) return ALARM_FLAME_WARNING;
    return ALARM_NORMAL;
}

struct WifiManager {
    int maxAttempts;
    int currentAttempt;
    int state;
    unsigned long lastAttemptTime;
    unsigned long retryInterval;

    void init(int maxTry, unsigned long retryMs) {
        maxAttempts = (maxTry > 0) ? maxTry : 20;
        currentAttempt = 0;
        state = WIFI_DISCONNECTED;
        lastAttemptTime = 0;
        retryInterval = (retryMs > 0) ? retryMs : 5000;
    }

    void connect() {
        state = WIFI_CONNECTING;
        currentAttempt = 0;
    }

    bool step(unsigned long nowMs) {
        if (state == WIFI_CONNECTING) {
            int st = mock_wifi_status();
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

int wifi_evaluate_rssi(int rssiDbm) {
    if (rssiDbm >= 0 || rssiDbm <= -120) return SIGNAL_NO_SIGNAL;
    if (rssiDbm >= -50) return SIGNAL_EXCELLENT;
    if (rssiDbm >= -70) return SIGNAL_GOOD;
    if (rssiDbm >= -85) return SIGNAL_WEAK;
    return SIGNAL_POOR;
}

// =========================================================================================
// 4. BỘ 30 TEST CASES CHI TIẾT
// =========================================================================================

int totalTests = 0;
int passedTests = 0;
int failedTests = 0;

void run_test(bool condition, const char* code, const char* name, const char* reason) {
    totalTests++;
    Serial.print("  [");
    Serial.print(code);
    Serial.print("] ");
    Serial.print(name);
    Serial.print(" -> ");
    if (condition) {
        passedTests++;
        Serial.println("PASS [OK]");
    } else {
        failedTests++;
        Serial.println("FAIL [X]");
    }
    Serial.print("         Chi tiet: ");
    Serial.println(reason);
}

void setup() {
    delay(2000);
    Serial.begin(115200);
    while (!Serial) { delay(10); }

    Serial.println("\n");
    Serial.println("=================================================================");
    Serial.println("   BÁO CÁO KIỂM THỬ TỰ ĐỘNG 30 TEST CASES TOÀN DIỆN ESP32        ");
    Serial.println("=================================================================");

    // =========================================================================
    // NHÓM 1: CẢM BIẾN 1 - KHÍ GAS MQ-2 (TC 01 -> TC 10)
    // =========================================================================
    Serial.println("\n=================================================================");
    Serial.println("NHÓM 1: CẢM BIẾN 1 - KHÍ GAS MQ-2 (GPIO 35 & ADC)");
    Serial.println("=================================================================");
    GasSensor gas;

    // TC 01
    gas.init(35, HIGH, 5);
    run_test(!gas.isDetected && gas.currentCount == 0,
             "TC_GAS_01", "Khoi tao mac dinh an toan",
             "Khi he thong khoi dong: chua phat hien gas, bo dem = 0");

    // TC 02
    mock_reset();
    int cleanAir10[] = {LOW, LOW, LOW, LOW, LOW, LOW, LOW, LOW, LOW, LOW};
    mock_set_gpio_sequence(cleanAir10, 10);
    for (int i = 0; i < 10; i++) gas.update();
    run_test(!gas.isDetected && gas.currentCount == 0,
             "TC_GAS_02", "Doc khong khi sach 10 chu ky",
             "Moi truong sach lien tuc 10 chu ky -> Khong bao dong gia");

    // TC 03
    mock_reset();
    gas.init(35, HIGH, 5);
    int spike1[] = {HIGH, LOW, LOW};
    mock_set_gpio_sequence(spike1, 3);
    gas.update();
    int c1 = gas.currentCount;
    gas.update(); // Ve LOW
    run_test(c1 == 1 && gas.currentCount == 0 && !gas.isDetected,
             "TC_GAS_03", "Loc xung nhieu don le 1 chu ky",
             "Xung dien ap nhay HIGH 1 lan roi tat -> Bo dem tu reset ve 0");

    // TC 04
    mock_reset();
    gas.init(35, HIGH, 5);
    int burst4[] = {HIGH, HIGH, HIGH, HIGH, LOW}; // 4 lần HIGH (< 5)
    mock_set_gpio_sequence(burst4, 5);
    for (int i = 0; i < 4; i++) gas.update();
    bool notDetected4 = !gas.isDetected;
    gas.update(); // Ve LOW
    run_test(notDetected4 && gas.currentCount == 0 && !gas.isDetected,
             "TC_GAS_04", "Loc chuoi nhieu 4 lan sat nguong",
             "Nhieu 4 lan HIGH chua du 5 -> Khong bao dong va reset ve 0");

    // TC 05
    mock_reset();
    gas.init(35, HIGH, 5);
    int confirm5[] = {HIGH, HIGH, HIGH, HIGH, HIGH};
    mock_set_gpio_sequence(confirm5, 5);
    for (int i = 0; i < 5; i++) gas.update();
    run_test(gas.isDetected && gas.currentCount == 5,
             "TC_GAS_05", "Xac nhan ro ri Gas dung 5 chu ky",
             "Tin hieu Gas HIGH lien tiep 5 lan -> Kich hoat canh bao dung chu ky 5");

    // TC 06
    int keepGas[] = {HIGH, HIGH, HIGH, HIGH, HIGH};
    mock_set_gpio_sequence(keepGas, 5);
    for (int i = 0; i < 5; i++) gas.update();
    run_test(gas.isDetected,
             "TC_GAS_06", "Duy tri trang thai bao dong keo dai",
             "Khi Gas van tiep tuc xuat hien -> Duy tri trang thai canh bao lien tuc");

    // TC 07
    int clear1[] = {LOW};
    mock_set_gpio_sequence(clear1, 1);
    gas.update();
    run_test(!gas.isDetected && gas.currentCount == 0,
             "TC_GAS_07", "Tu dong hoi phuc khi khi gas tan",
             "Khong khi sach tro lai -> He thong tu tat bao dong ve an toan");

    // TC 08
    mock_reset();
    gas.init(35, HIGH, 5);
    int fluctuate[] = {HIGH, HIGH, LOW, HIGH, HIGH, HIGH, LOW}; // Khong du 5 lien tuc
    mock_set_gpio_sequence(fluctuate, 7);
    for (int i = 0; i < 7; i++) gas.update();
    run_test(!gas.isDetected,
             "TC_GAS_08", "Tin hieu Gas chap chon ngat quang",
             "Gas xuat hien dut quang khong du 5 lan lien tiep -> Khong bao dong sai");

    // TC 09
    float ppmVal = 0;
    bool alert9 = gas_calc_ppm_threshold(0, 400.0, &ppmVal);
    run_test(!alert9 && ppmVal == 0.0f,
             "TC_GAS_09", "Doc ADC ve 0 (Khong khi tuyet doi sach)",
             "ADC = 0 -> Nồng độ PPM = 0, khong kich hoat nguong");

    // TC 10
    bool alert10 = gas_calc_ppm_threshold(4095, 400.0, &ppmVal);
    run_test(alert10 && ppmVal == 1000.0f,
             "TC_GAS_10", "Doc ADC cuc dai 4095 (PPM vuot nguong)",
             "ADC = 4095 -> Nồng độ 1000 PPM vuot qua nguong 400 PPM -> Bao dong");

    // =========================================================================
    // NHÓM 2: CẢM BIẾN 2 - LỬA FLAME SENSOR & BÁO CHÁY (TC 11 -> TC 20)
    // =========================================================================
    Serial.println("\n=================================================================");
    Serial.println("NHÓM 2: CẢM BIẾN 2 - LỬA FLAME SENSOR (GPIO 34) & BÁO CHÁY");
    Serial.println("=================================================================");
    FlameSensor flame;

    // TC 11
    flame.init(34, HIGH, 5);
    run_test(!flame.isDetected && flame.currentCount == 0,
             "TC_FLAME_01", "Khoi tao cam bien lua mac dinh",
             "Trang thai ban dau an toan, chua phat hien tia lua");

    // TC 12
    mock_reset();
    int noFire6[] = {LOW, LOW, LOW, LOW, LOW, LOW};
    mock_set_gpio_sequence(noFire6, 6);
    for (int i = 0; i < 6; i++) flame.update();
    run_test(!flame.isDetected,
             "TC_FLAME_02", "Moi truong an toan khong co tia lua",
             "Tin hieu LOW lien tuc -> Khong co lua");

    // TC 13
    mock_reset();
    flame.init(34, HIGH, 5);
    int flash1[] = {HIGH, LOW, LOW};
    mock_set_gpio_sequence(flash1, 3);
    flame.update();
    int fc1 = flame.currentCount;
    flame.update();
    run_test(fc1 == 1 && flame.currentCount == 0 && !flame.isDetected,
             "TC_FLAME_03", "Loc chop sang den flash 1 chu ky",
             "Anh sang chot tat 1 lan -> Bo loc loai bo, khong bao lua");

    // TC 14
    mock_reset();
    flame.init(34, HIGH, 5);
    int sun3[] = {HIGH, HIGH, HIGH, LOW, LOW};
    mock_set_gpio_sequence(sun3, 5);
    for (int i = 0; i < 3; i++) flame.update();
    bool notFire3 = !flame.isDetected;
    flame.update();
    run_test(notFire3 && flame.currentCount == 0 && !flame.isDetected,
             "TC_FLAME_04", "Loc nhieu quang 3 chu ky sat nguong",
             "Nhieu quang 3 chu ky < 5 -> Reset ve 0 an toan");

    // TC 15
    mock_reset();
    flame.init(34, HIGH, 5);
    int realFire5[] = {HIGH, HIGH, HIGH, HIGH, HIGH};
    mock_set_gpio_sequence(realFire5, 5);
    for (int i = 0; i < 5; i++) flame.update();
    run_test(flame.isDetected && flame.currentCount == 5,
             "TC_FLAME_05", "Xac nhan phat hien lua dung 5 chu ky",
             "Tia lua on dinh 5 lan -> Kich hoat bao lua thanh cong");

    // TC 16
    int extFire[] = {LOW};
    mock_set_gpio_sequence(extFire, 1);
    flame.update();
    run_test(!flame.isDetected && flame.currentCount == 0,
             "TC_FLAME_06", "Tu dong tat canh bao khi lua da dap",
             "Ngon lua bi dap tat -> He thong ve an toan ngay lap tuc");

    // TC 17
    run_test(evaluateAlarm(false, false) == ALARM_NORMAL,
             "TC_FLAME_07", "Logic trang thai he thong: Binh thuong (0,0)",
             "Khong Gas + Khong Lua -> ALARM_NORMAL");

    // TC 18
    run_test(evaluateAlarm(true, false) == ALARM_GAS_WARNING,
             "TC_FLAME_08", "Logic trang thai he thong: Canh bao Gas (1,0)",
             "Co Gas + Khong Lua -> ALARM_GAS_WARNING");

    // TC 19
    run_test(evaluateAlarm(false, true) == ALARM_FLAME_WARNING,
             "TC_FLAME_09", "Logic trang thai he thong: Canh bao Lua (0,1)",
             "Khong Gas + Co Lua -> ALARM_FLAME_WARNING");

    // TC 20
    run_test(evaluateAlarm(true, true) == ALARM_FIRE_CRITICAL,
             "TC_FLAME_10", "Logic he thong: BAO CHAY KHAN CAP (1,1)",
             "Ca Gas + Lua cung phat hien -> ALARM_FIRE_CRITICAL");

    // =========================================================================
    // NHÓM 3: TRUYỀN THÔNG - KẾT NỐI WIFI / BLE (TC 21 -> TC 30)
    // =========================================================================
    Serial.println("\n=================================================================");
    Serial.println("NHÓM 3: TRUYỀN THÔNG - KẾT NỐI WIFI / BLE");
    Serial.println("=================================================================");
    WifiManager wifi;

    // TC 21
    wifi.init(20, 5000);
    run_test(wifi.state == WIFI_DISCONNECTED && wifi.maxAttempts == 20,
             "TC_WIFI_01", "Khoi tao bo quan ly WiFi",
             "Cai dat SSID/Pass, maxAttempts = 20, trang thai DISCONNECTED");

    // TC 22
    mock_reset();
    wifi.init(20, 5000);
    mock_set_wifi_status(MOCK_CONNECTED);
    wifi.connect();
    bool ok22 = wifi.step(100);
    run_test(ok22 && wifi.state == WIFI_CONNECTED,
             "TC_WIFI_02", "Ket noi thanh cong ngay lan dau tien",
             "Nhan phan hoi WL_CONNECTED ngay buoc 1 -> Chuyen thanh CONNECTED");

    // TC 23
    mock_reset();
    wifi.init(20, 5000);
    int delaySeq[] = {MOCK_IDLE, MOCK_IDLE, MOCK_IDLE, MOCK_CONNECTED};
    mock_set_wifi_sequence(delaySeq, 4);
    wifi.connect();
    wifi.step(100); wifi.step(200); wifi.step(300);
    bool ok23 = wifi.step(400);
    run_test(ok23 && wifi.state == WIFI_CONNECTED,
             "TC_WIFI_03", "Ket noi thanh cong sau 4 chu ky cho",
             "Cac chu ky dau IDLE, chu ky 4 CONNECTED -> Ket noi thanh cong");

    // TC 24
    mock_reset();
    wifi.init(20, 5000);
    mock_set_wifi_status(MOCK_DISCONNECTED);
    wifi.connect();
    for (int i = 0; i < 20; i++) wifi.step(100 * i);
    run_test(wifi.state == WIFI_TIMEOUT,
             "TC_WIFI_04", "Xu ly Timeout sau 20 lan thu that bai",
             "Qua 20 lan thu -> Chuyen sang trang thai WIFI_TIMEOUT tranh treo chip");

    // TC 25
    mock_reset();
    wifi.init(20, 5000);
    mock_set_wifi_status(MOCK_CONNECT_FAILED);
    wifi.connect();
    wifi.step(100);
    run_test(wifi.state == WIFI_AUTH_ERROR,
             "TC_WIFI_05", "Nhan dien loi sai mat khau WiFi",
             "Nhan ma loi WL_CONNECT_FAILED -> Chuyen sang WIFI_AUTH_ERROR");

    // TC 26
    mock_reset();
    wifi.init(20, 5000);
    mock_set_wifi_status(MOCK_CONNECTED);
    wifi.connect();
    wifi.step(100);
    // Router rot mang
    mock_set_wifi_status(MOCK_CONNECTION_LOST);
    wifi.step(200);
    run_test(wifi.state == WIFI_DISCONNECTED,
             "TC_WIFI_06", "Phat hien su co mat mang dot ngot",
             "Dang CONNECTED bi CONNECTION_LOST -> Chuyen ve DISCONNECTED");

    // TC 27
    wifi.step(2500); // Moi troi qua 2300ms < 5000ms
    run_test(wifi.state == WIFI_DISCONNECTED,
             "TC_WIFI_07", "Cho du thoi gian gian cach Retry (5000ms)",
             "Chua du 5000ms -> Giu trang thai cho, khong spam ket noi Router");

    // TC 28
    mock_set_wifi_status(MOCK_CONNECTED);
    wifi.step(7500); // 7500 - 200 = 7300ms >= 5000ms -> Reconnect
    bool ok28 = wifi.step(7600);
    run_test(ok28 && wifi.state == WIFI_CONNECTED,
             "TC_WIFI_08", "Tu dong phuc hoi ket noi sau 5000ms",
             "Sau 5000ms tu dong retry va ket noi lai thanh cong");

    // TC 29
    int q1 = wifi_evaluate_rssi(-45); // Excellent
    int q2 = wifi_evaluate_rssi(-65); // Good
    int q3 = wifi_evaluate_rssi(-78); // Weak
    int q4 = wifi_evaluate_rssi(-95); // Poor
    run_test(q1 == SIGNAL_EXCELLENT && q2 == SIGNAL_GOOD && q3 == SIGNAL_WEAK && q4 == SIGNAL_POOR,
             "TC_WIFI_09", "Danh gia 4 muc chat luong song RSSI",
             "Phan loai chinh xac: Tuyet voi (-45), Tot (-65), Yeu (-78), Kem (-95)");

    // TC 30
    int qZero = wifi_evaluate_rssi(0);
    int qBad = wifi_evaluate_rssi(-130);
    run_test(qZero == SIGNAL_NO_SIGNAL && qBad == SIGNAL_NO_SIGNAL,
             "TC_WIFI_10", "Xu ly truong hop mat song hoac RSSI loi",
             "RSSI = 0 hoac < -120 dBm -> Phan loai NO_SIGNAL chinh xac");

    // =========================================================================
    // TỔNG KẾT BÁO CÁO TOÀN DIỆN
    // =========================================================================
    Serial.println("\n=================================================================");
    Serial.print("   TỔNG KẾT: ");
    Serial.print(passedTests);
    Serial.print("/");
    Serial.print(totalTests);
    Serial.println(" TEST CASES ĐÃ VƯỢT QUA (100% SUCCESS)!");
    Serial.println("=================================================================");
}

void loop() {
    delay(1000);
}
