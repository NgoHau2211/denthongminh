#include "unity.h"
#include "sensor_gas.h"
#include "mock_esp_hal.h"

#define TEST_GAS_PIN 35
#define TEST_ACTIVE_LEVEL HIGH
#define TEST_CONFIRM_COUNT 5

static gas_sensor_t g_gasSensor;

static void setup_gas_test(void)
{
    mock_hal_reset();
    gas_sensor_init(&g_gasSensor, TEST_GAS_PIN, TEST_ACTIVE_LEVEL, TEST_CONFIRM_COUNT);
}

// =========================================================================================
// NHÓM 1: 10 TEST CASES CHO CẢM BIẾN 1 (KHÍ GAS MQ-2 - GPIO 35 & ADC)
// =========================================================================================

// TC_GAS_01: Khởi tạo mặc định an toàn
void test_gas_01_init_default_state(void)
{
    setup_gas_test();
    TEST_ASSERT_EQUAL_INT(TEST_GAS_PIN, g_gasSensor.pin);
    TEST_ASSERT_EQUAL_INT(TEST_ACTIVE_LEVEL, g_gasSensor.activeLevel);
    TEST_ASSERT_EQUAL_INT(TEST_CONFIRM_COUNT, g_gasSensor.confirmCount);
    TEST_ASSERT_EQUAL_INT(0, gas_sensor_get_confirm_count(&g_gasSensor));
    TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));
}

// TC_GAS_02: Đọc không khí sạch 10 chu kỳ liên tiếp
void test_gas_02_pure_clean_air_10_cycles(void)
{
    setup_gas_test();
    int cleanAir10[] = {LOW, LOW, LOW, LOW, LOW, LOW, LOW, LOW, LOW, LOW};
    mock_hal_set_gpio_sequence(TEST_GAS_PIN, cleanAir10, 10);

    for (int i = 0; i < 10; i++)
    {
        gas_sensor_update(&g_gasSensor);
        TEST_ASSERT_FALSE_MESSAGE(gas_sensor_is_detected(&g_gasSensor), "Khong duoc bao dong khi khong khi sach");
        TEST_ASSERT_EQUAL_INT(0, gas_sensor_get_confirm_count(&g_gasSensor));
    }
}

// TC_GAS_03: Lọc xung nhiễu đơn lẻ 1 chu kỳ
void test_gas_03_single_spike_noise_rejected(void)
{
    setup_gas_test();
    int spike1[] = {HIGH, LOW, LOW};
    mock_hal_set_gpio_sequence(TEST_GAS_PIN, spike1, 3);

    gas_sensor_update(&g_gasSensor);
    TEST_ASSERT_EQUAL_INT(1, gas_sensor_get_confirm_count(&g_gasSensor));
    TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));

    gas_sensor_update(&g_gasSensor); // Ve LOW
    TEST_ASSERT_EQUAL_INT(0, gas_sensor_get_confirm_count(&g_gasSensor));
    TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));
}

// TC_GAS_04: Lọc chuỗi nhiễu 4 lần sát ngưỡng
void test_gas_04_sub_threshold_burst_rejected(void)
{
    setup_gas_test();
    int burst4[] = {HIGH, HIGH, HIGH, HIGH, LOW};
    mock_hal_set_gpio_sequence(TEST_GAS_PIN, burst4, 5);

    for (int i = 0; i < 4; i++)
    {
        gas_sensor_update(&g_gasSensor);
        TEST_ASSERT_EQUAL_INT(i + 1, gas_sensor_get_confirm_count(&g_gasSensor));
        TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));
    }

    gas_sensor_update(&g_gasSensor); // Ve LOW
    TEST_ASSERT_EQUAL_INT(0, gas_sensor_get_confirm_count(&g_gasSensor));
    TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));
}

// TC_GAS_05: Xác nhận rò rỉ Gas đúng 5 chu kỳ
void test_gas_05_exact_5_cycles_confirmed(void)
{
    setup_gas_test();
    int confirm5[] = {HIGH, HIGH, HIGH, HIGH, HIGH};
    mock_hal_set_gpio_sequence(TEST_GAS_PIN, confirm5, 5);

    for (int i = 0; i < 4; i++)
    {
        gas_sensor_update(&g_gasSensor);
        TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));
    }

    gas_sensor_update(&g_gasSensor); // Chu ky 5
    TEST_ASSERT_EQUAL_INT(5, gas_sensor_get_confirm_count(&g_gasSensor));
    TEST_ASSERT_TRUE(gas_sensor_is_detected(&g_gasSensor));
}

// TC_GAS_06: Duy trì trạng thái báo động kéo dài
void test_gas_06_extended_gas_exposure(void)
{
    setup_gas_test();
    int longGas[] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};
    mock_hal_set_gpio_sequence(TEST_GAS_PIN, longGas, 8);

    for (int i = 0; i < 8; i++) gas_sensor_update(&g_gasSensor);
    TEST_ASSERT_TRUE(gas_sensor_is_detected(&g_gasSensor));
}

// TC_GAS_07: Tự động hồi phục khi khí gas tan
void test_gas_07_quick_clear_recovery(void)
{
    setup_gas_test();
    int seq[] = {HIGH, HIGH, HIGH, HIGH, HIGH, LOW};
    mock_hal_set_gpio_sequence(TEST_GAS_PIN, seq, 6);

    for (int i = 0; i < 5; i++) gas_sensor_update(&g_gasSensor);
    TEST_ASSERT_TRUE(gas_sensor_is_detected(&g_gasSensor));

    gas_sensor_update(&g_gasSensor); // Ve LOW
    TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));
    TEST_ASSERT_EQUAL_INT(0, gas_sensor_get_confirm_count(&g_gasSensor));
}

// TC_GAS_08: Tín hiệu Gas chập chờn ngắt quãng
void test_gas_08_intermittent_gas_fluctuation(void)
{
    setup_gas_test();
    int fluctuate[] = {HIGH, HIGH, LOW, HIGH, HIGH, HIGH, LOW};
    mock_hal_set_gpio_sequence(TEST_GAS_PIN, fluctuate, 7);

    for (int i = 0; i < 7; i++) gas_sensor_update(&g_gasSensor);
    TEST_ASSERT_FALSE(gas_sensor_is_detected(&g_gasSensor));
}

// TC_GAS_09: Đọc ADC = 0 (Không khí tuyệt đối sạch)
void test_gas_09_analog_adc_zero_calib(void)
{
    float ppm = 0;
    bool alert = gas_sensor_check_ppm_threshold(0, 400.0f, &ppm);
    TEST_ASSERT_FALSE(alert);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, ppm);
}

// TC_GAS_10: Đọc ADC cực đại 4095 (PPM vượt ngưỡng)
void test_gas_10_analog_adc_max_overflow(void)
{
    float ppm = 0;
    bool alert = gas_sensor_check_ppm_threshold(4095, 400.0f, &ppm);
    TEST_ASSERT_TRUE(alert);
    TEST_ASSERT_EQUAL_FLOAT(1000.0f, ppm);
}

void run_sensor_gas_tests(void)
{
    RUN_TEST(test_gas_01_init_default_state);
    RUN_TEST(test_gas_02_pure_clean_air_10_cycles);
    RUN_TEST(test_gas_03_single_spike_noise_rejected);
    RUN_TEST(test_gas_04_sub_threshold_burst_rejected);
    RUN_TEST(test_gas_05_exact_5_cycles_confirmed);
    RUN_TEST(test_gas_06_extended_gas_exposure);
    RUN_TEST(test_gas_07_quick_clear_recovery);
    RUN_TEST(test_gas_08_intermittent_gas_fluctuation);
    RUN_TEST(test_gas_09_analog_adc_zero_calib);
    RUN_TEST(test_gas_10_analog_adc_max_overflow);
}
