#include "sensor_flame.h"
#include "esp_hal.h"

void flame_sensor_init(flame_sensor_t *sensor, int pin, int activeLevel, int confirmCount)
{
    if (!sensor) return;
    sensor->pin = pin;
    sensor->activeLevel = activeLevel;
    sensor->confirmCount = (confirmCount > 0) ? confirmCount : 1;
    sensor->currentRaw = (activeLevel == HIGH) ? LOW : HIGH;
    sensor->currentCount = 0;
    sensor->isDetected = false;
}

void flame_sensor_process_sample(flame_sensor_t *sensor, int rawValue)
{
    if (!sensor) return;
    sensor->currentRaw = rawValue;

    bool flameNow = (sensor->currentRaw == sensor->activeLevel);

    if (flameNow)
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

void flame_sensor_update(flame_sensor_t *sensor)
{
    if (!sensor) return;
    int raw = hal_gpio_read(sensor->pin);
    flame_sensor_process_sample(sensor, raw);
}

bool flame_sensor_is_detected(const flame_sensor_t *sensor)
{
    return sensor ? sensor->isDetected : false;
}

int flame_sensor_get_raw(const flame_sensor_t *sensor)
{
    return sensor ? sensor->currentRaw : 0;
}

int flame_sensor_get_confirm_count(const flame_sensor_t *sensor)
{
    return sensor ? sensor->currentCount : 0;
}

void flame_sensor_reset(flame_sensor_t *sensor)
{
    if (!sensor) return;
    sensor->currentCount = 0;
    sensor->isDetected = false;
}

flame_danger_level_t flame_sensor_evaluate_analog(int adcRaw, int warningThreshold, int criticalThreshold)
{
    if (adcRaw >= criticalThreshold)
    {
        return FLAME_LEVEL_CRITICAL;
    }
    else if (adcRaw >= warningThreshold)
    {
        return FLAME_LEVEL_WARNING;
    }
    else
    {
        return FLAME_LEVEL_SAFE;
    }
}
