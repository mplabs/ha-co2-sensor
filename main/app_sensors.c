#include "app_sensors.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/adc.h"
#include "driver/i2c.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "app_sensors";

#define APP_I2C_PORT CONFIG_APP_I2C_PORT
#define APP_I2C_SDA_GPIO CONFIG_APP_I2C_SDA_GPIO
#define APP_I2C_SCL_GPIO CONFIG_APP_I2C_SCL_GPIO
#define APP_I2C_FREQ_HZ CONFIG_APP_I2C_FREQ_HZ

#if CONFIG_APP_BATTERY_ENABLE
#define APP_BATTERY_ENABLE 1
#define APP_BATTERY_ADC_CHANNEL CONFIG_APP_BATTERY_ADC_CHANNEL
#define APP_BATTERY_ADC_ATTEN CONFIG_APP_BATTERY_ADC_ATTEN
#define APP_BATTERY_DIVIDER_NUM CONFIG_APP_BATTERY_DIVIDER_NUM
#define APP_BATTERY_DIVIDER_DEN CONFIG_APP_BATTERY_DIVIDER_DEN
#define APP_BATTERY_MIN_MV CONFIG_APP_BATTERY_MIN_MV
#define APP_BATTERY_MAX_MV CONFIG_APP_BATTERY_MAX_MV
#else
#define APP_BATTERY_ENABLE 0
#endif

#define SCD4X_I2C_ADDR 0x62
#define SCD4X_CMD_START_MEASUREMENT 0x21B1
#define SCD4X_CMD_READ_MEASUREMENT 0xEC05

static bool s_i2c_initialized;
static bool s_scd4x_started;
static TickType_t s_next_ready_tick;

#if APP_BATTERY_ENABLE
static adc_oneshot_unit_handle_t s_adc_handle;
static adc_cali_handle_t s_adc_cali_handle;
static bool s_adc_calibrated;
static bool s_adc_initialized;
#endif

static uint8_t scd4x_crc(const uint8_t *data, size_t len)
{
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            if (crc & 0x80) {
                crc = (uint8_t)((crc << 1) ^ 0x31);
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

static esp_err_t scd4x_write_cmd(uint16_t cmd)
{
    uint8_t buffer[2] = { (uint8_t)(cmd >> 8), (uint8_t)(cmd & 0xFF) };
    return i2c_master_write_to_device(APP_I2C_PORT, SCD4X_I2C_ADDR, buffer, sizeof(buffer), pdMS_TO_TICKS(1000));
}

static esp_err_t scd4x_read_measurement(int *co2_ppm, float *humidity_rh)
{
    uint8_t cmd[2] = { (uint8_t)(SCD4X_CMD_READ_MEASUREMENT >> 8), (uint8_t)(SCD4X_CMD_READ_MEASUREMENT & 0xFF) };
    uint8_t data[9] = {0};

    esp_err_t err = i2c_master_write_read_device(
        APP_I2C_PORT,
        SCD4X_I2C_ADDR,
        cmd,
        sizeof(cmd),
        data,
        sizeof(data),
        pdMS_TO_TICKS(1000));
    if (err != ESP_OK) {
        return err;
    }

    if (scd4x_crc(data, 2) != data[2] || scd4x_crc(data + 3, 2) != data[5] || scd4x_crc(data + 6, 2) != data[8]) {
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t co2_raw = (uint16_t)((data[0] << 8) | data[1]);
    uint16_t humidity_raw = (uint16_t)((data[6] << 8) | data[7]);

    if (co2_ppm != NULL) {
        *co2_ppm = (int)co2_raw;
    }

    if (humidity_rh != NULL) {
        *humidity_rh = 100.0f * (float)humidity_raw / 65535.0f;
    }

    return ESP_OK;
}

#if APP_BATTERY_ENABLE
static esp_err_t app_adc_calibration_init(adc_unit_t unit, adc_atten_t atten, adc_cali_handle_t *out_handle)
{
    if (out_handle == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = unit,
        .atten = atten,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    return adc_cali_create_scheme_curve_fitting(&cali_config, out_handle);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t cali_config = {
        .unit_id = unit,
        .atten = atten,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    return adc_cali_create_scheme_line_fitting(&cali_config, out_handle);
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

static esp_err_t app_battery_init_once(void)
{
    if (s_adc_initialized) {
        return ESP_OK;
    }

    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };

    esp_err_t err = adc_oneshot_new_unit(&init_cfg, &s_adc_handle);
    if (err != ESP_OK) {
        return err;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = (adc_atten_t)APP_BATTERY_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    err = adc_oneshot_config_channel(s_adc_handle, (adc_channel_t)APP_BATTERY_ADC_CHANNEL, &chan_cfg);
    if (err != ESP_OK) {
        return err;
    }

    err = app_adc_calibration_init(ADC_UNIT_1, chan_cfg.atten, &s_adc_cali_handle);
    if (err == ESP_OK) {
        s_adc_calibrated = true;
    } else {
        s_adc_calibrated = false;
    }

    s_adc_initialized = true;
    return ESP_OK;
}

static bool app_battery_read(float *battery_v, int *battery_pct)
{
    if (battery_v == NULL || battery_pct == NULL) {
        return false;
    }

    if (APP_BATTERY_DIVIDER_DEN == 0 || APP_BATTERY_MAX_MV <= APP_BATTERY_MIN_MV) {
        return false;
    }

    if (app_battery_init_once() != ESP_OK) {
        return false;
    }

    int raw = 0;
    esp_err_t err = adc_oneshot_read(s_adc_handle, (adc_channel_t)APP_BATTERY_ADC_CHANNEL, &raw);
    if (err != ESP_OK) {
        return false;
    }

    int voltage_mv = 0;
    if (s_adc_calibrated) {
        err = adc_cali_raw_to_voltage(s_adc_cali_handle, raw, &voltage_mv);
        if (err != ESP_OK) {
            return false;
        }
    } else {
        voltage_mv = (raw * 3300) / 4095;
    }

    int battery_mv = (voltage_mv * APP_BATTERY_DIVIDER_NUM) / APP_BATTERY_DIVIDER_DEN;
    int pct = (battery_mv - APP_BATTERY_MIN_MV) * 100 / (APP_BATTERY_MAX_MV - APP_BATTERY_MIN_MV);
    if (pct < 0) {
        pct = 0;
    } else if (pct > 100) {
        pct = 100;
    }

    *battery_v = battery_mv / 1000.0f;
    *battery_pct = pct;
    return true;
}
#endif

static esp_err_t app_i2c_init_once(void)
{
    if (s_i2c_initialized) {
        return ESP_OK;
    }

    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = APP_I2C_SDA_GPIO,
        .scl_io_num = APP_I2C_SCL_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = APP_I2C_FREQ_HZ,
    };

    esp_err_t err = i2c_param_config(APP_I2C_PORT, &conf);
    if (err != ESP_OK) {
        return err;
    }

    err = i2c_driver_install(APP_I2C_PORT, conf.mode, 0, 0, 0);
    if (err != ESP_OK) {
        return err;
    }

    s_i2c_initialized = true;
    return ESP_OK;
}

bool app_sensors_init(void)
{
    esp_err_t err = app_i2c_init_once();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "i2c init failed: %s", esp_err_to_name(err));
        return false;
    }

    err = scd4x_write_cmd(SCD4X_CMD_START_MEASUREMENT);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "scd4x start failed: %s", esp_err_to_name(err));
        return false;
    }

    s_scd4x_started = true;
    s_next_ready_tick = xTaskGetTickCount() + pdMS_TO_TICKS(5000);
    return true;
}

bool app_sensors_read(app_measurement_t *out)
{
    if (out == NULL || !s_scd4x_started) {
        return false;
    }

    if (xTaskGetTickCount() < s_next_ready_tick) {
        return false;
    }

    int co2_ppm = 0;
    float humidity_rh = 0.0f;
    esp_err_t err = scd4x_read_measurement(&co2_ppm, &humidity_rh);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "scd4x read failed: %s", esp_err_to_name(err));
        return false;
    }

    out->co2_ppm = co2_ppm;
    out->humidity_rh = humidity_rh;
    out->battery_pct = 0;
    out->battery_v = 0.0f;
    out->battery_pct_valid = false;
    out->battery_v_valid = false;

#if APP_BATTERY_ENABLE
    float battery_v = 0.0f;
    int battery_pct = 0;
    if (app_battery_read(&battery_v, &battery_pct)) {
        out->battery_v = battery_v;
        out->battery_pct = battery_pct;
        out->battery_v_valid = true;
        out->battery_pct_valid = true;
    }
#endif

    out->rssi_dbm = 0;
    s_next_ready_tick = xTaskGetTickCount() + pdMS_TO_TICKS(5000);
    return true;
}
