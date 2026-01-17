#ifndef APP_WIFI_H
#define APP_WIFI_H

#include "app_config.h"
#include "esp_err.h"

esp_err_t app_wifi_connect(const app_config_t *cfg);
int app_wifi_get_rssi_dbm(void);

#endif
