#include "app_sensors.h"

#include "esp_log.h"

static const char *TAG = "app_sensors";

bool app_sensors_init(void)
{
    ESP_LOGI(TAG, "sensor init not implemented");
    return false;
}

bool app_sensors_read(app_measurement_t *out)
{
    if (out == NULL) {
        return false;
    }

    ESP_LOGI(TAG, "sensor read not implemented");
    return false;
}
