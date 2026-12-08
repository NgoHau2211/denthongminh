#include "unity.h"
#include "wifi_manager.h"
#include "mock_esp_hal.h"

static wifi_manager_t g_wifiMgr;

static void setup_wifi_test(void)
{
    mock_hal_reset();
    wifi_manager_init(&g_wifiMgr, "TestSSID", "Password123", 20, 5000);
}

// =========================================================================================
// NHÓM 3: 10 TEST CASES CHO TRUYỀN THÔNG (WIFI / BLE)
// =========================================================================================

// TC_WIFI_01: Khởi tạo mặc định
void test_wifi_01_init_state(void)
{
    setup_wifi_test();
    TEST_ASSERT_EQUAL_STRING("TestSSID", g_wifiMgr.ssid);
    TEST_ASSERT_EQUAL_STRING("Password123", g_wifiMgr.password);
    TEST_ASSERT_EQUAL_INT(20, g_wifiMgr.maxAttempts);
    TEST_ASSERT_EQUAL(WIFI_STATUS_DISCONNECTED, g_wifiMgr.state);
}

// TC_WIFI_02: Kết nối thành công ngay lần đầu tiên
void test_wifi_02_immediate_connect_success(void)
{
    setup_wifi_test();
    mock_hal_set_wifi_status(MOCK_WL_CONNECTED);
    mock_hal_set_wifi_ip("192.168.1.150");

    wifi_manager_connect(&g_wifiMgr);
    bool ok = wifi_manager_step(&g_wifiMgr, 100);

    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_EQUAL(WIFI_STATUS_CONNECTED, g_wifiMgr.state);
    TEST_ASSERT_EQUAL_STRING("192.168.1.150", g_wifiMgr.ipAddress);
}

// TC_WIFI_03: Kết nối thành công sau 4 chu kỳ chờ
void test_wifi_03_delayed_connect_success(void)
{
    setup_wifi_test();
    mock_wl_status_t seq[] = {MOCK_WL_IDLE_STATUS, MOCK_WL_IDLE_STATUS, MOCK_WL_IDLE_STATUS, MOCK_WL_CONNECTED};
    mock_hal_set_wifi_status_sequence(seq, 4);

    wifi_manager_connect(&g_wifiMgr);
    wifi_manager_step(&g_wifiMgr, 100);
    wifi_manager_step(&g_wifiMgr, 200);
    wifi_manager_step(&g_wifiMgr, 300);
    bool ok = wifi_manager_step(&g_wifiMgr, 400);

    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_EQUAL(WIFI_STATUS_CONNECTED, g_wifiMgr.state);
}

// TC_WIFI_04: Xử lý Timeout sau 20 lần thử thất bại
void test_wifi_04_max_retries_timeout(void)
{
    setup_wifi_test();
    mock_hal_set_wifi_status(MOCK_WL_DISCONNECTED);

    wifi_manager_connect(&g_wifiMgr);
    for (int i = 0; i < 20; i++) wifi_manager_step(&g_wifiMgr, 100 * i);

    TEST_ASSERT_EQUAL(WIFI_STATUS_TIMEOUT_FAILED, g_wifiMgr.state);
    TEST_ASSERT_FALSE(wifi_manager_is_connected(&g_wifiMgr));
}

// TC_WIFI_05: Nhận diện lỗi sai mật khẩu
void test_wifi_05_wrong_password_auth_error(void)
{
    setup_wifi_test();
    mock_hal_set_wifi_status(MOCK_WL_CONNECT_FAILED);

    wifi_manager_connect(&g_wifiMgr);
    wifi_manager_step(&g_wifiMgr, 100);

    TEST_ASSERT_EQUAL(WIFI_STATUS_AUTH_ERROR, g_wifiMgr.state);
    TEST_ASSERT_FALSE(wifi_manager_is_connected(&g_wifiMgr));
}

// TC_WIFI_06: Phát hiện sự cố mất mạng đột ngột
void test_wifi_06_connection_lost_detection(void)
{
    setup_wifi_test();
    mock_hal_set_wifi_status(MOCK_WL_CONNECTED);
    wifi_manager_connect(&g_wifiMgr);
    wifi_manager_step(&g_wifiMgr, 100);
    TEST_ASSERT_TRUE(wifi_manager_is_connected(&g_wifiMgr));

    mock_hal_set_wifi_status(MOCK_WL_CONNECTION_LOST);
    wifi_manager_step(&g_wifiMgr, 200);
    TEST_ASSERT_EQUAL(WIFI_STATUS_DISCONNECTED, g_wifiMgr.state);
}

// TC_WIFI_07: Giữ khoảng thời gian chờ Retry (chưa đủ 5000ms)
void test_wifi_07_retry_timer_hold(void)
{
    setup_wifi_test();
    mock_hal_set_wifi_status(MOCK_WL_CONNECTED);
    wifi_manager_connect(&g_wifiMgr);
    wifi_manager_step(&g_wifiMgr, 100);

    mock_hal_set_wifi_status(MOCK_WL_CONNECTION_LOST);
    wifi_manager_step(&g_wifiMgr, 200);

    wifi_manager_step(&g_wifiMgr, 2500); // 2500 - 200 = 2300ms < 5000ms
    TEST_ASSERT_EQUAL(WIFI_STATUS_DISCONNECTED, g_wifiMgr.state);
}

// TC_WIFI_08: Tự động phục hồi kết nối sau 5000ms
void test_wifi_08_auto_reconnect_success(void)
{
    setup_wifi_test();
    mock_hal_set_wifi_status(MOCK_WL_CONNECTED);
    wifi_manager_connect(&g_wifiMgr);
    wifi_manager_step(&g_wifiMgr, 100);

    mock_hal_set_wifi_status(MOCK_WL_CONNECTION_LOST);
    wifi_manager_step(&g_wifiMgr, 200);

    mock_hal_set_wifi_status(MOCK_WL_CONNECTED);
    wifi_manager_step(&g_wifiMgr, 7500); // 7500 - 200 = 7300ms >= 5000ms
    TEST_ASSERT_EQUAL(WIFI_STATUS_CONNECTING, g_wifiMgr.state);

    wifi_manager_step(&g_wifiMgr, 7600);
    TEST_ASSERT_TRUE(wifi_manager_is_connected(&g_wifiMgr));
}

// TC_WIFI_09: Đánh giá 4 mức cường độ RSSI
void test_wifi_09_rssi_quality_levels(void)
{
    TEST_ASSERT_EQUAL(SIGNAL_EXCELLENT, wifi_evaluate_rssi(-45));
    TEST_ASSERT_EQUAL(SIGNAL_GOOD, wifi_evaluate_rssi(-65));
    TEST_ASSERT_EQUAL(SIGNAL_WEAK, wifi_evaluate_rssi(-78));
    TEST_ASSERT_EQUAL(SIGNAL_POOR, wifi_evaluate_rssi(-95));
}

// TC_WIFI_10: Xử lý RSSI = 0 hoặc mất sóng
void test_wifi_10_rssi_no_signal_bounds(void)
{
    TEST_ASSERT_EQUAL(SIGNAL_DISCONNECTED, wifi_evaluate_rssi(0));
    TEST_ASSERT_EQUAL(SIGNAL_DISCONNECTED, wifi_evaluate_rssi(-130));
}

void run_wifi_tests(void)
{
    RUN_TEST(test_wifi_01_init_state);
    RUN_TEST(test_wifi_02_immediate_connect_success);
    RUN_TEST(test_wifi_03_delayed_connect_success);
    RUN_TEST(test_wifi_04_max_retries_timeout);
    RUN_TEST(test_wifi_05_wrong_password_auth_error);
    RUN_TEST(test_wifi_06_connection_lost_detection);
    RUN_TEST(test_wifi_07_retry_timer_hold);
    RUN_TEST(test_wifi_08_auto_reconnect_success);
    RUN_TEST(test_wifi_09_rssi_quality_levels);
    RUN_TEST(test_wifi_10_rssi_no_signal_bounds);
}
