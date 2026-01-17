#ifndef APP_MQTT_H
#define APP_MQTT_H

#include "app_config.h"
#include "esp_err.h"

esp_err_t app_mqtt_connect(const app_config_t *cfg);
esp_err_t app_mqtt_publish_discovery(const app_config_t *cfg);
esp_err_t app_mqtt_publish_state(const char *json_payload);

#endif
