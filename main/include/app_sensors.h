#ifndef APP_SENSORS_H
#define APP_SENSORS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int co2_ppm;
    float humidity_rh;
    int battery_pct;
    float battery_v;
    int rssi_dbm;
    bool battery_pct_valid;
    bool battery_v_valid;
} app_measurement_t;

bool app_sensors_init(void);
bool app_sensors_read(app_measurement_t *out);

#endif
