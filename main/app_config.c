#include "app_config.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "app_config";
static const char *APP_CONFIG_NAMESPACE = "cfg";
static const char *APP_CONFIG_KEY = "blob";

void app_config_set_defaults(app_config_t *cfg)
{
    if (cfg == NULL) {
        return;
    }

    memset(cfg, 0, sizeof(*cfg));
    cfg->version = APP_CONFIG_VERSION;
    cfg->mqtt_port = 1883;
    cfg->measure_interval_s = 60;
    cfg->deep_sleep_enable = false;
}

bool app_config_load(app_config_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open(APP_CONFIG_NAMESPACE, NVS_READONLY, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return false;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs open failed: %s", esp_err_to_name(err));
        return false;
    }

    app_config_t temp;
    size_t size = sizeof(temp);
    err = nvs_get_blob(handle, APP_CONFIG_KEY, &temp, &size);
    nvs_close(handle);

    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return false;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs get failed: %s", esp_err_to_name(err));
        return false;
    }
    if (size != sizeof(temp) || temp.version != APP_CONFIG_VERSION) {
        ESP_LOGW(TAG, "config version mismatch");
        return false;
    }

    *cfg = temp;
    return true;
}

bool app_config_save(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open(APP_CONFIG_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs open failed: %s", esp_err_to_name(err));
        return false;
    }

    app_config_t temp = *cfg;
    temp.version = APP_CONFIG_VERSION;

    err = nvs_set_blob(handle, APP_CONFIG_KEY, &temp, sizeof(temp));
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs save failed: %s", esp_err_to_name(err));
        return false;
    }

    return true;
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

    if (cfg->measure_interval_s == 0) {
        return false;
    }

    return true;
}

void app_config_clear(void)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(APP_CONFIG_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs open failed: %s", esp_err_to_name(err));
        return;
    }

    err = nvs_erase_all(handle);
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs erase failed: %s", esp_err_to_name(err));
    }
}
