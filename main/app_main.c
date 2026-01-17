#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_sleep.h"
#include "sdkconfig.h"

#include "app_config.h"
#include "app_mqtt.h"
#include "app_provisioning.h"
#include "app_sensors.h"
#include "app_wifi.h"

static const char *TAG = "app_main";

static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static void maybe_factory_reset(void)
{
    int gpio_num = CONFIG_APP_FACTORY_RESET_GPIO;
    if (gpio_num == 255) {
        return;
    }

    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << gpio_num,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = CONFIG_APP_FACTORY_RESET_ACTIVE_LOW ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = CONFIG_APP_FACTORY_RESET_ACTIVE_LOW ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    if (gpio_config(&cfg) != ESP_OK) {
        return;
    }

    int level = gpio_get_level(gpio_num);
    bool pressed = CONFIG_APP_FACTORY_RESET_ACTIVE_LOW ? (level == 0) : (level != 0);
    if (pressed) {
        ESP_LOGW(TAG, "factory reset triggered");
        app_config_clear();
    }
}

void app_main(void)
{
    init_nvs();
    maybe_factory_reset();

    app_config_t cfg;
    app_config_set_defaults(&cfg);

    bool loaded = app_config_load(&cfg);
    if (!loaded || !app_config_is_valid(&cfg)) {
        ESP_LOGW(TAG, "no valid config; entering provisioning mode");
        app_provisioning_start();
        return;
    }

    if (app_wifi_connect(&cfg) != ESP_OK) {
        ESP_LOGW(TAG, "wifi connect failed; entering provisioning mode");
        app_provisioning_start();
        return;
    }

    if (app_mqtt_connect(&cfg) != ESP_OK) {
        ESP_LOGW(TAG, "mqtt connect failed; entering provisioning mode");
        app_provisioning_start();
        return;
    }

    if (app_mqtt_publish_discovery(&cfg) != ESP_OK) {
        ESP_LOGW(TAG, "mqtt discovery publish failed");
    }

    if (!app_sensors_init()) {
        ESP_LOGW(TAG, "sensor init failed; continuing without measurements");
    }

    while (true) {
        app_measurement_t measurement = {0};
        if (app_sensors_read(&measurement)) {
            measurement.rssi_dbm = app_wifi_get_rssi_dbm();
            char payload[192] = {0};
            int len = snprintf(
                payload,
                sizeof(payload),
                "{\"co2_ppm\":%d,\"humidity_rh\":%.2f",
                measurement.co2_ppm,
                measurement.humidity_rh);

            if (len > 0 && len < (int)sizeof(payload)) {
                if (measurement.battery_pct_valid) {
                    len += snprintf(
                        payload + len,
                        sizeof(payload) - len,
                        ",\"battery_pct\":%d",
                        measurement.battery_pct);
                }

                if (measurement.battery_v_valid) {
                    len += snprintf(
                        payload + len,
                        sizeof(payload) - len,
                        ",\"battery_v\":%.2f",
                        measurement.battery_v);
                }

                len += snprintf(
                    payload + len,
                    sizeof(payload) - len,
                    ",\"rssi_dbm\":%d}",
                    measurement.rssi_dbm);
            }

            if (len > 0 && len < (int)sizeof(payload)) {
                if (app_mqtt_publish_state(payload) != ESP_OK) {
                    ESP_LOGW(TAG, "mqtt state publish failed");
                }
            }
        }

        if (cfg.deep_sleep_enable) {
            ESP_LOGI(TAG, "entering deep sleep for %u seconds", cfg.measure_interval_s);
            esp_deep_sleep((uint64_t)cfg.measure_interval_s * 1000000ULL);
        }

        vTaskDelay(pdMS_TO_TICKS(cfg.measure_interval_s * 1000));
    }
}
