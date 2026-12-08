#include "unity.h"
#include "sensor_flame.h"
#include "alarm_logic.h"
#include "mock_esp_hal.h"

#define TEST_FLAME_PIN 34
#define TEST_ACTIVE_LEVEL HIGH
#define TEST_CONFIRM_COUNT 5

static flame_sensor_t g_flameSensor;

static void setup_flame_test(void)
{
    mock_hal_reset();
    flame_sensor_init(&g_flameSensor, TEST_FLAME_PIN, TEST_ACTIVE_LEVEL, TEST_CONFIRM_COUNT);
}

// =========================================================================================
// NHÓM 2: 10 TEST CASES CHO CẢM BIẾN 2 (LỬA FLAME) & BÁO CHÁY
// =========================================================================================

// TC_FLAME_01: Khởi tạo mặc định an toàn
void test_flame_01_init_default_state(void)
{
    setup_flame_test();
    TEST_ASSERT_EQUAL_INT(TEST_FLAME_PIN, g_flameSensor.pin);
    TEST_ASSERT_EQUAL_INT(0, flame_sensor_get_confirm_count(&g_flameSensor));
    TEST_ASSERT_FALSE(flame_sensor_is_detected(&g_flameSensor));
}

// TC_FLAME_02: Môi trường an toàn không có tia lửa
void test_flame_02_no_fire_environment(void)
{
    setup_flame_test();
    int noFire6[] = {LOW, LOW, LOW, LOW, LOW, LOW};
    mock_hal_set_gpio_sequence(TEST_FLAME_PIN, noFire6, 6);

    for (int i = 0; i < 6; i++)
    {
        flame_sensor_update(&g_flameSensor);
        TEST_ASSERT_FALSE(flame_sensor_is_detected(&g_flameSensor));
    }
}

// TC_FLAME_03: Lọc chớp sáng đèn flash 1 chu kỳ
void test_flame_03_camera_flash_noise_rejected(void)
{
    setup_flame_test();
    int flash1[] = {HIGH, LOW, LOW};
    mock_hal_set_gpio_sequence(TEST_FLAME_PIN, flash1, 3);

    flame_sensor_update(&g_flameSensor);
    TEST_ASSERT_EQUAL_INT(1, flame_sensor_get_confirm_count(&g_flameSensor));
    TEST_ASSERT_FALSE(flame_sensor_is_detected(&g_flameSensor));

    flame_sensor_update(&g_flameSensor);
    TEST_ASSERT_EQUAL_INT(0, flame_sensor_get_confirm_count(&g_flameSensor));
    TEST_ASSERT_FALSE(flame_sensor_is_detected(&g_flameSensor));
}

// TC_FLAME_04: Lọc nhiễu quang 3 chu kỳ sát ngưỡng
void test_flame_04_sunlight_flicker_noise_rejected(void)
{
    setup_flame_test();
    int sun3[] = {HIGH, HIGH, HIGH, LOW, LOW};
    mock_hal_set_gpio_sequence(TEST_FLAME_PIN, sun3, 5);

    for (int i = 0; i < 3; i++)
    {
        flame_sensor_update(&g_flameSensor);
        TEST_ASSERT_EQUAL_INT(i + 1, flame_sensor_get_confirm_count(&g_flameSensor));
        TEST_ASSERT_FALSE(flame_sensor_is_detected(&g_flameSensor));
    }

    flame_sensor_update(&g_flameSensor);
    TEST_ASSERT_EQUAL_INT(0, flame_sensor_get_confirm_count(&g_flameSensor));
    TEST_ASSERT_FALSE(flame_sensor_is_detected(&g_flameSensor));
}

// TC_FLAME_05: Xác nhận phát hiện lửa đúng 5 chu kỳ
void test_flame_05_confirmed_fire_5_cycles(void)
{
    setup_flame_test();
    int realFire5[] = {HIGH, HIGH, HIGH, HIGH, HIGH};
    mock_hal_set_gpio_sequence(TEST_FLAME_PIN, realFire5, 5);

    for (int i = 0; i < 5; i++)
    {
        flame_sensor_update(&g_flameSensor);
    }
    TEST_ASSERT_TRUE(flame_sensor_is_detected(&g_flameSensor));
}

// TC_FLAME_06: Tự động tắt cảnh báo khi lửa đã dập
void test_flame_06_fire_extinguished_recovery(void)
{
    setup_flame_test();
    int seq[] = {HIGH, HIGH, HIGH, HIGH, HIGH, LOW};
    mock_hal_set_gpio_sequence(TEST_FLAME_PIN, seq, 6);

    for (int i = 0; i < 5; i++) flame_sensor_update(&g_flameSensor);
    TEST_ASSERT_TRUE(flame_sensor_is_detected(&g_flameSensor));

    flame_sensor_update(&g_flameSensor);
    TEST_ASSERT_FALSE(flame_sensor_is_detected(&g_flameSensor));
    TEST_ASSERT_EQUAL_INT(0, flame_sensor_get_confirm_count(&g_flameSensor));
}

// TC_FLAME_07: Logic trạng thái Bình thường (0,0)
void test_flame_07_alarm_matrix_normal(void)
{
    alarm_state_t st = alarm_evaluate_state(false, false);
    TEST_ASSERT_EQUAL(ALARM_STATE_NORMAL, st);
    TEST_ASSERT_FALSE(alarm_should_activate_buzzer(st));
}

// TC_FLAME_08: Logic trạng thái Cảnh báo Gas (1,0)
void test_flame_08_alarm_matrix_gas_warning(void)
{
    alarm_state_t st = alarm_evaluate_state(true, false);
    TEST_ASSERT_EQUAL(ALARM_STATE_GAS_WARNING, st);
    TEST_ASSERT_TRUE(alarm_should_activate_buzzer(st));
}

// TC_FLAME_09: Logic trạng thái Cảnh báo Lửa (0,1)
void test_flame_09_alarm_matrix_flame_warning(void)
{
    alarm_state_t st = alarm_evaluate_state(false, true);
    TEST_ASSERT_EQUAL(ALARM_STATE_FLAME_WARNING, st);
    TEST_ASSERT_TRUE(alarm_should_activate_buzzer(st));
}

// TC_FLAME_10: Logic BÁO CHÁY KHẨN CẤP (1,1)
void test_flame_10_alarm_matrix_fire_emergency(void)
{
    alarm_state_t st = alarm_evaluate_state(true, true);
    TEST_ASSERT_EQUAL(ALARM_STATE_FIRE_ALARM, st);
    TEST_ASSERT_TRUE(alarm_should_activate_buzzer(st));
}

void run_sensor_flame_tests(void)
{
    RUN_TEST(test_flame_01_init_default_state);
    RUN_TEST(test_flame_02_no_fire_environment);
    RUN_TEST(test_flame_03_camera_flash_noise_rejected);
    RUN_TEST(test_flame_04_sunlight_flicker_noise_rejected);
    RUN_TEST(test_flame_05_confirmed_fire_5_cycles);
    RUN_TEST(test_flame_06_fire_extinguished_recovery);
    RUN_TEST(test_flame_07_alarm_matrix_normal);
    RUN_TEST(test_flame_08_alarm_matrix_gas_warning);
    RUN_TEST(test_flame_09_alarm_matrix_flame_warning);
    RUN_TEST(test_flame_10_alarm_matrix_fire_emergency);
}
