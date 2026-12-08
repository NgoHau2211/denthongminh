#include <stdio.h>
#include "unity.h"
#include "mock_esp_hal.h"

// Khai báo prototype các test suite
void run_sensor_gas_tests(void);
void run_sensor_flame_tests(void);
void run_wifi_tests(void);

void setUp(void)
{
    // Được Unity gọi tự động trước mỗi hàm test
}

void tearDown(void)
{
    // Được Unity gọi tự động sau mỗi hàm test
}

int main(void)
{
    UNITY_BEGIN();

    printf("\n=========================================================\n");
    printf("     HE THONG KIEM THU TU DONG UNITY CHO DU AN ESP32      \n");
    printf("=========================================================\n\n");

    printf("[1/3] CHAY KIEM THU: CAM BIEN 1 (KHI GAS MQ-2)\n");
    printf("---------------------------------------------------------\n");
    run_sensor_gas_tests();

    printf("\n[2/3] CHAY KIEM THU: CAM BIEN 2 (CAM BIEN LUA FLAME)\n");
    printf("---------------------------------------------------------\n");
    run_sensor_flame_tests();

    printf("\n[3/3] CHAY KIEM THU: KET NOI WIFI / BLE\n");
    printf("---------------------------------------------------------\n");
    run_wifi_tests();

    printf("\n=========================================================\n");
    printf("             TONG KET KET QUA TEST UNITY                 \n");
    printf("=========================================================\n");

    return UNITY_END();
}
