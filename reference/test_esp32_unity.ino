/*
 * ==============================================================================
 * TEST ESP32 ON-DEVICE UNITY RUNNER
 * ==============================================================================
 * File này dùng để nạp trực tiếp lên kit ESP32 (Arduino IDE hoặc PlatformIO)
 * Kết quả kiểm thử Unit Test sẽ được in trực tiếp ra Serial Monitor (Baud 115200).
 * ==============================================================================
 */

#include <Arduino.h>
#include "unity/unity.h"
#include "include/sensor_gas.h"
#include "include/sensor_flame.h"
#include "include/alarm_logic.h"
#include "include/wifi_manager.h"
#include "test/mocks/mock_esp_hal.h"

// Khai báo prototype các hàm test
extern void run_sensor_gas_tests(void);
extern void run_sensor_flame_tests(void);
extern void run_wifi_tests(void);

void setup()
{
    // Chờ 2 giây để Serial Monitor ổn định
    delay(2000);
    Serial.begin(115200);
    while (!Serial) { delay(10); }

    Serial.println("\n");
    Serial.println("=========================================================");
    Serial.println("     ESP32 ON-DEVICE UNITY UNIT TEST RUNNER              ");
    Serial.println("=========================================================");

    Serial.println("\n--- DANG CHAY TEST CAM BIEN 1 (GAS MQ-2) ---");
    run_sensor_gas_tests();

    Serial.println("\n--- DANG CHAY TEST CAM BIEN 2 (FLAME LUA) ---");
    run_sensor_flame_tests();

    Serial.println("\n--- DANG CHAY TEST KET NOI WIFI / BLE ---");
    run_wifi_tests();

    Serial.println("\n=========================================================");
    Serial.println("            DA HOAN THANH TAT CA CAC TEST               ");
    Serial.println("=========================================================");
}

void loop()
{
    // Khong can lap lai trong loop
    delay(1000);
}
