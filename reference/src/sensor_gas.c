#include "sensor_gas.h"
#include "esp_hal.h"
#include <string.h>

void gas_sensor_init(gas_sensor_t *sensor, int pin, int activeLevel, int confirmCount)
{
    if (!sensor) return;
    sensor->pin = pin;
    sensor->activeLevel = activeLevel;
    sensor->confirmCount = (confirmCount > 0) ? confirmCount : 1;
    sensor->currentRaw = (activeLevel == HIGH) ? LOW : HIGH;
    sensor->currentCount = 0;
    sensor->isDetected = false;
}

void gas_sensor_process_sample(gas_sensor_t *sensor, int rawValue)
{
    if (!sensor) return;
    sensor->currentRaw = rawValue;

    bool gasNow = (sensor->currentRaw == sensor->activeLevel);

    if (gasNow)
    {
        if (sensor->currentCount < sensor->confirmCount)
        {
            sensor->currentCount++;
        }
    }
    else
    {
        sensor->currentCount = 0;
    }

    sensor->isDetected = (sensor->currentCount >= sensor->confirmCount);
}

void gas_sensor_update(gas_sensor_t *sensor)
{
    if (!sensor) return;
    int raw = hal_gpio_read(sensor->pin);
    gas_sensor_process_sample(sensor, raw);
}

bool gas_sensor_is_detected(const gas_sensor_t *sensor)
{
    return sensor ? sensor->isDetected : false;
}

int gas_sensor_get_raw(const gas_sensor_t *sensor)
{
    return sensor ? sensor->currentRaw : 0;
}

int gas_sensor_get_confirm_count(const gas_sensor_t *sensor)
{
    return sensor ? sensor->currentCount : 0;
}

void gas_sensor_reset(gas_sensor_t *sensor)
{
    if (!sensor) return;
    sensor->currentCount = 0;
    sensor->isDetected = false;
}

bool gas_sensor_check_ppm_threshold(int adcRaw, float thresholdPpm, float *calculatedPpm)
{
    if (adcRaw < 0) adcRaw = 0;
    if (adcRaw > 4095) adcRaw = 4095;

    // Giả lập công thức chuyển đổi ADC 12-bit ESP32 sang ước lượng PPM (0 - 1000 ppm)
    // PPM = (ADC / 4095.0) * 1000.0
    float ppm = ((float)adcRaw / 4095.0f) * 1000.0f;
    if (calculatedPpm)
    {
        *calculatedPpm = ppm;
    }

    return (ppm >= thresholdPpm);
}
