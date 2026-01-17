#include "app_config.h"

#include <string.h>

#include "esp_log.h"

static const char *TAG = "app_config";

void app_config_set_defaults(app_config_t *cfg)
{
    if (cfg == NULL) {
        return;
    }

    memset(cfg, 0, sizeof(*cfg));
    cfg->mqtt_port = 1883;
    cfg->measure_interval_s = 60;
    cfg->deep_sleep_enable = false;
}

bool app_config_load(app_config_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }

    ESP_LOGI(TAG, "config load not implemented");
    return false;
}

bool app_config_save(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }

    ESP_LOGI(TAG, "config save not implemented");
    return false;
}

bool app_config_is_valid(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }

    if (cfg->wifi_ssid[0] == '\0') {
        return false;
    }

    if (cfg->mqtt_host[0] == '\0' || cfg->mqtt_port == 0) {
        return false;
    }

    return true;
}

void app_config_clear(void)
{
    ESP_LOGI(TAG, "config clear not implemented");
}
