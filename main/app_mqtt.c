#include "app_mqtt.h"

#include "esp_log.h"

static const char *TAG = "app_mqtt";

esp_err_t app_mqtt_connect(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "MQTT connect not implemented");
    return ESP_OK;
}

esp_err_t app_mqtt_publish_discovery(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "MQTT discovery publish not implemented");
    return ESP_OK;
}

esp_err_t app_mqtt_publish_state(const char *json_payload)
{
    if (json_payload == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "MQTT state publish not implemented");
    return ESP_OK;
}
