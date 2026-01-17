#include "app_wifi.h"

#include "esp_log.h"

static const char *TAG = "app_wifi";

esp_err_t app_wifi_connect(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Wi-Fi connect not implemented");
    return ESP_OK;
}

int app_wifi_get_rssi_dbm(void)
{
    return 0;
}
