#include "wifi_manager.h"
#include <string.h>
#include <stdio.h>

void wifi_manager_init(wifi_manager_t *mgr, const char *ssid, const char *password, int maxAttempts, unsigned long retryIntervalMs)
{
    if (!mgr) return;
    memset(mgr, 0, sizeof(wifi_manager_t));
    if (ssid) strncpy(mgr->ssid, ssid, sizeof(mgr->ssid) - 1);
    if (password) strncpy(mgr->password, password, sizeof(mgr->password) - 1);
    mgr->maxAttempts = (maxAttempts > 0) ? maxAttempts : 20;
    mgr->currentAttempt = 0;
    mgr->state = WIFI_STATUS_DISCONNECTED;
    mgr->lastAttemptTime = 0;
    mgr->retryIntervalMs = (retryIntervalMs > 0) ? retryIntervalMs : 5000;
    mgr->ipAddress[0] = '\0';
}

void wifi_manager_connect(wifi_manager_t *mgr)
{
    if (!mgr) return;
    mgr->state = WIFI_STATUS_CONNECTING;
    mgr->currentAttempt = 0;
    hal_wifi_begin(mgr->ssid, mgr->password);
}

bool wifi_manager_step(wifi_manager_t *mgr, unsigned long currentTimeMs)
{
    if (!mgr) return false;

    if (mgr->state == WIFI_STATUS_CONNECTING)
    {
        mock_wl_status_t status = hal_wifi_status();
        mgr->currentAttempt++;

        if (status == MOCK_WL_CONNECTED)
        {
            mgr->state = WIFI_STATUS_CONNECTED;
            const char* ip = hal_wifi_get_ip();
            if (ip) {
                strncpy(mgr->ipAddress, ip, sizeof(mgr->ipAddress) - 1);
            }
            return true;
        }
        else if (status == MOCK_WL_CONNECT_FAILED)
        {
            mgr->state = WIFI_STATUS_AUTH_ERROR;
            mgr->lastAttemptTime = currentTimeMs;
            return false;
        }
        else if (mgr->currentAttempt >= mgr->maxAttempts)
        {
            mgr->state = WIFI_STATUS_TIMEOUT_FAILED;
            mgr->lastAttemptTime = currentTimeMs;
            return false;
        }
    }
    else if (mgr->state == WIFI_STATUS_CONNECTED)
    {
        mock_wl_status_t status = hal_wifi_status();
        if (status != MOCK_WL_CONNECTED)
        {
            wifi_manager_handle_loss(mgr, currentTimeMs);
        }
    }
    else if (mgr->state == WIFI_STATUS_TIMEOUT_FAILED || mgr->state == WIFI_STATUS_AUTH_ERROR || mgr->state == WIFI_STATUS_DISCONNECTED)
    {
        // Kiểm tra xem đã đến thời điểm retry chưa
        if (currentTimeMs - mgr->lastAttemptTime >= mgr->retryIntervalMs)
        {
            wifi_manager_connect(mgr);
        }
    }

    return false;
}

bool wifi_manager_is_connected(const wifi_manager_t *mgr)
{
    return (mgr && mgr->state == WIFI_STATUS_CONNECTED);
}

wifi_signal_quality_t wifi_evaluate_rssi(int rssiDbm)
{
    if (rssiDbm >= 0 || rssiDbm <= -120)
    {
        return SIGNAL_DISCONNECTED;
    }
    else if (rssiDbm >= -50)
    {
        return SIGNAL_EXCELLENT;
    }
    else if (rssiDbm >= -70)
    {
        return SIGNAL_GOOD;
    }
    else if (rssiDbm >= -85)
    {
        return SIGNAL_WEAK;
    }
    else
    {
        return SIGNAL_POOR;
    }
}

const char* wifi_state_to_string(wifi_conn_state_t state)
{
    switch (state)
    {
        case WIFI_STATUS_DISCONNECTED:   return "DISCONNECTED";
        case WIFI_STATUS_CONNECTING:     return "CONNECTING";
        case WIFI_STATUS_CONNECTED:      return "CONNECTED";
        case WIFI_STATUS_TIMEOUT_FAILED: return "TIMEOUT_FAILED";
        case WIFI_STATUS_AUTH_ERROR:     return "AUTH_ERROR";
        default:                         return "UNKNOWN";
    }
}

void wifi_manager_handle_loss(wifi_manager_t *mgr, unsigned long currentTimeMs)
{
    if (!mgr) return;
    mgr->state = WIFI_STATUS_DISCONNECTED;
    mgr->ipAddress[0] = '\0';
    mgr->lastAttemptTime = currentTimeMs;
}
