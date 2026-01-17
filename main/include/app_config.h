#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#define APP_WIFI_SSID_MAX 32
#define APP_WIFI_PASS_MAX 64
#define APP_MQTT_HOST_MAX 64
#define APP_MQTT_USER_MAX 64
#define APP_MQTT_PASS_MAX 64
#define APP_CONFIG_VERSION 1

typedef struct {
    uint32_t version;
    char wifi_ssid[APP_WIFI_SSID_MAX];
    char wifi_pass[APP_WIFI_PASS_MAX];
    char mqtt_host[APP_MQTT_HOST_MAX];
    uint16_t mqtt_port;
    char mqtt_user[APP_MQTT_USER_MAX];
    char mqtt_pass[APP_MQTT_PASS_MAX];
    uint32_t measure_interval_s;
    bool deep_sleep_enable;
} app_config_t;

void app_config_set_defaults(app_config_t *cfg);
bool app_config_load(app_config_t *cfg);
bool app_config_save(const app_config_t *cfg);
bool app_config_is_valid(const app_config_t *cfg);
void app_config_clear(void);

#endif
