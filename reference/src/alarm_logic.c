#include "alarm_logic.h"

alarm_state_t alarm_evaluate_state(bool gasDetected, bool flameDetected)
{
    if (gasDetected && flameDetected)
    {
        return ALARM_STATE_FIRE_ALARM;
    }
    else if (gasDetected)
    {
        return ALARM_STATE_GAS_WARNING;
    }
    else if (flameDetected)
    {
        return ALARM_STATE_FLAME_WARNING;
    }
    else
    {
        return ALARM_STATE_NORMAL;
    }
}

const char* alarm_get_state_str(alarm_state_t state)
{
    switch (state)
    {
        case ALARM_STATE_NORMAL:
            return "NORMAL";
        case ALARM_STATE_GAS_WARNING:
            return "GAS";
        case ALARM_STATE_FLAME_WARNING:
            return "FLAME";
        case ALARM_STATE_FIRE_ALARM:
            return "FIRE";
        default:
            return "UNKNOWN";
    }
}

bool alarm_should_activate_buzzer(alarm_state_t state)
{
    return (state != ALARM_STATE_NORMAL);
}
