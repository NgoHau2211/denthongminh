#include "mock_esp_hal.h"
#include <string.h>

static int s_gpio_read_values[MAX_PIN_COUNT];
static int s_gpio_write_values[MAX_PIN_COUNT];
static int s_adc_read_values[MAX_PIN_COUNT];

// Sequence simulation for GPIO
static int s_gpio_sequences[MAX_PIN_COUNT][MAX_SEQUENCE_LEN];
static int s_gpio_seq_len[MAX_PIN_COUNT];
static int s_gpio_seq_idx[MAX_PIN_COUNT];

// Sequence simulation for WiFi status
static mock_wl_status_t s_wifi_status_seq[MAX_SEQUENCE_LEN];
static int s_wifi_seq_len = 0;
static int s_wifi_seq_idx = 0;
static mock_wl_status_t s_single_wifi_status = MOCK_WL_DISCONNECTED;

static unsigned long s_mock_millis = 0;
static char s_mock_ip[16] = "192.168.1.100";
static int s_mock_rssi = -60;

void mock_hal_reset(void)
{
    memset(s_gpio_read_values, 0, sizeof(s_gpio_read_values));
    memset(s_gpio_write_values, 0, sizeof(s_gpio_write_values));
    memset(s_adc_read_values, 0, sizeof(s_adc_read_values));
    memset(s_gpio_seq_len, 0, sizeof(s_gpio_seq_len));
    memset(s_gpio_seq_idx, 0, sizeof(s_gpio_seq_idx));
    s_wifi_seq_len = 0;
    s_wifi_seq_idx = 0;
    s_single_wifi_status = MOCK_WL_DISCONNECTED;
    s_mock_millis = 0;
    strncpy(s_mock_ip, "192.168.1.100", sizeof(s_mock_ip));
    s_mock_rssi = -60;
}

void mock_hal_set_gpio_read(int pin, int value)
{
    if (pin >= 0 && pin < MAX_PIN_COUNT)
    {
        s_gpio_read_values[pin] = value;
        s_gpio_seq_len[pin] = 0; // Tắt sequence nếu dùng static
    }
}

void mock_hal_set_gpio_sequence(int pin, const int *values, int length)
{
    if (pin >= 0 && pin < MAX_PIN_COUNT && values && length > 0)
    {
        int copy_len = (length < MAX_SEQUENCE_LEN) ? length : MAX_SEQUENCE_LEN;
        memcpy(s_gpio_sequences[pin], values, copy_len * sizeof(int));
        s_gpio_seq_len[pin] = copy_len;
        s_gpio_seq_idx[pin] = 0;
    }
}

void mock_hal_set_adc_read(int pin, int value)
{
    if (pin >= 0 && pin < MAX_PIN_COUNT)
    {
        s_adc_read_values[pin] = value;
    }
}

void mock_hal_set_millis(unsigned long ms)
{
    s_mock_millis = ms;
}

void mock_hal_advance_millis(unsigned long deltaMs)
{
    s_mock_millis += deltaMs;
}

void mock_hal_set_wifi_status(mock_wl_status_t status)
{
    s_single_wifi_status = status;
    s_wifi_seq_len = 0;
}

void mock_hal_set_wifi_status_sequence(const mock_wl_status_t *statuses, int length)
{
    if (statuses && length > 0)
    {
        int copy_len = (length < MAX_SEQUENCE_LEN) ? length : MAX_SEQUENCE_LEN;
        memcpy(s_wifi_status_seq, statuses, copy_len * sizeof(mock_wl_status_t));
        s_wifi_seq_len = copy_len;
        s_wifi_seq_idx = 0;
    }
}

void mock_hal_set_wifi_ip(const char *ip)
{
    if (ip) {
        strncpy(s_mock_ip, ip, sizeof(s_mock_ip) - 1);
    }
}

void mock_hal_set_wifi_rssi(int rssi)
{
    s_mock_rssi = rssi;
}

int mock_hal_get_last_gpio_write(int pin)
{
    if (pin >= 0 && pin < MAX_PIN_COUNT)
    {
        return s_gpio_write_values[pin];
    }
    return 0;
}

// -------------------------------------------------------------
// Triển khai các hàm HAL phục vụ Test
// -------------------------------------------------------------

int hal_gpio_read(int pin)
{
    if (pin >= 0 && pin < MAX_PIN_COUNT)
    {
        if (s_gpio_seq_len[pin] > 0)
        {
            int val = s_gpio_sequences[pin][s_gpio_seq_idx[pin]];
            if (s_gpio_seq_idx[pin] + 1 < s_gpio_seq_len[pin])
            {
                s_gpio_seq_idx[pin]++;
            }
            return val;
        }
        return s_gpio_read_values[pin];
    }
    return 0;
}

void hal_gpio_write(int pin, int val)
{
    if (pin >= 0 && pin < MAX_PIN_COUNT)
    {
        s_gpio_write_values[pin] = val;
    }
}

int hal_adc_read(int pin)
{
    if (pin >= 0 && pin < MAX_PIN_COUNT)
    {
        return s_adc_read_values[pin];
    }
    return 0;
}

unsigned long hal_millis(void)
{
    return s_mock_millis;
}

void hal_delay(unsigned long ms)
{
    s_mock_millis += ms;
}

void hal_wifi_begin(const char *ssid, const char *password)
{
    (void)ssid;
    (void)password;
    // Bắt đầu chu kỳ kết nối
}

mock_wl_status_t hal_wifi_status(void)
{
    if (s_wifi_seq_len > 0)
    {
        mock_wl_status_t status = s_wifi_status_seq[s_wifi_seq_idx];
        if (s_wifi_seq_idx + 1 < s_wifi_seq_len)
        {
            s_wifi_seq_idx++;
        }
        return status;
    }
    return s_single_wifi_status;
}

const char* hal_wifi_get_ip(void)
{
    return s_mock_ip;
}

int hal_wifi_get_rssi(void)
{
    return s_mock_rssi;
}
