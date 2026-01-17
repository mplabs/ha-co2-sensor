#include "app_mqtt.h"

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "mqtt_client.h"

static const char *TAG = "app_mqtt";

static EventGroupHandle_t s_mqtt_event_group;
static const int MQTT_CONNECTED_BIT = BIT0;
static const int MQTT_FAIL_BIT = BIT1;

static esp_mqtt_client_handle_t s_mqtt_client;
static char s_node_id[32];
static char s_base_topic[64];
static char s_state_topic[80];
static char s_status_topic[80];

static void build_node_id(void)
{
    if (s_node_id[0] != '\0') {
        return;
    }

    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(
        s_node_id,
        sizeof(s_node_id),
        "esp32c6_%02x%02x%02x%02x%02x%02x",
        mac[0],
        mac[1],
        mac[2],
        mac[3],
        mac[4],
        mac[5]);
}

static void build_topics(void)
{
    build_node_id();
    snprintf(s_base_topic, sizeof(s_base_topic), "iot/co2/%s", s_node_id);
    snprintf(s_state_topic, sizeof(s_state_topic), "%s/state", s_base_topic);
    snprintf(s_status_topic, sizeof(s_status_topic), "%s/status", s_base_topic);
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    (void)handler_args;
    (void)base;
    (void)event_data;

    if (event_id == MQTT_EVENT_CONNECTED) {
        xEventGroupSetBits(s_mqtt_event_group, MQTT_CONNECTED_BIT);
        return;
    }

    if (event_id == MQTT_EVENT_DISCONNECTED || event_id == MQTT_EVENT_ERROR) {
        xEventGroupSetBits(s_mqtt_event_group, MQTT_FAIL_BIT);
    }
}

static esp_err_t publish_discovery_sensor(
    const char *object_id,
    const char *name,
    const char *device_class,
    const char *unit,
    const char *value_template)
{
    if (s_mqtt_client == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    char topic[128] = {0};
    snprintf(
        topic,
        sizeof(topic),
        "homeassistant/sensor/%s/%s/config",
        s_node_id,
        object_id);

    char device_name[64] = {0};
    snprintf(device_name, sizeof(device_name), "CO2 Sensor %s", s_node_id);

    char payload[512] = {0};
    int len = snprintf(
        payload,
        sizeof(payload),
        "{"
        "\"name\":\"%s\","
        "\"state_topic\":\"%s\","
        "\"availability_topic\":\"%s\","
        "\"payload_available\":\"online\","
        "\"payload_not_available\":\"offline\","
        "\"unit_of_measurement\":\"%s\","
        "\"device_class\":\"%s\","
        "\"state_class\":\"measurement\","
        "\"value_template\":\"%s\","
        "\"unique_id\":\"%s_%s\","
        "\"object_id\":\"%s\","
        "\"device\":{"
        "\"identifiers\":[\"%s\"],"
        "\"name\":\"%s\","
        "\"manufacturer\":\"Seeed Studio\","
        "\"model\":\"XIAO ESP32C6 + SCD4x\""
        "}"
        "}",
        name,
        s_state_topic,
        s_status_topic,
        unit,
        device_class,
        value_template,
        s_node_id,
        object_id,
        object_id,
        s_node_id,
        device_name);

    if (len <= 0 || len >= (int)sizeof(payload)) {
        return ESP_ERR_NO_MEM;
    }

    int msg_id = esp_mqtt_client_publish(s_mqtt_client, topic, payload, 0, 1, 1);
    return msg_id < 0 ? ESP_FAIL : ESP_OK;
}

esp_err_t app_mqtt_connect(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    build_topics();

    if (s_mqtt_event_group == NULL) {
        s_mqtt_event_group = xEventGroupCreate();
        if (s_mqtt_event_group == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }

    const int max_retries = 5;
    for (int attempt = 0; attempt < max_retries; attempt++) {
        if (s_mqtt_client != NULL) {
            esp_mqtt_client_stop(s_mqtt_client);
            esp_mqtt_client_destroy(s_mqtt_client);
            s_mqtt_client = NULL;
        }

        esp_mqtt_client_config_t mqtt_cfg = {
            .broker.address.hostname = cfg->mqtt_host,
            .broker.address.port = cfg->mqtt_port,
            .credentials.username = cfg->mqtt_user[0] != '\0' ? cfg->mqtt_user : NULL,
            .credentials.authentication.password = cfg->mqtt_pass[0] != '\0' ? cfg->mqtt_pass : NULL,
            .session.last_will.topic = s_status_topic,
            .session.last_will.msg = "offline",
            .session.last_will.msg_len = 7,
            .session.last_will.qos = 1,
            .session.last_will.retain = true,
        };

        s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
        if (s_mqtt_client == NULL) {
            return ESP_FAIL;
        }

        esp_mqtt_client_register_event(s_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);

        esp_err_t err = esp_mqtt_client_start(s_mqtt_client);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "mqtt start failed: %s", esp_err_to_name(err));
            return err;
        }

        xEventGroupClearBits(s_mqtt_event_group, MQTT_CONNECTED_BIT | MQTT_FAIL_BIT);
        EventBits_t bits = xEventGroupWaitBits(
            s_mqtt_event_group,
            MQTT_CONNECTED_BIT | MQTT_FAIL_BIT,
            pdTRUE,
            pdFALSE,
            pdMS_TO_TICKS(15000));

        if (bits & MQTT_CONNECTED_BIT) {
            esp_mqtt_client_publish(s_mqtt_client, s_status_topic, "online", 0, 1, 1);
            return ESP_OK;
        }

        ESP_LOGW(TAG, "mqtt connect attempt %d failed", attempt + 1);
        vTaskDelay(pdMS_TO_TICKS(500 * (attempt + 1)));
    }

    return ESP_ERR_TIMEOUT;
}

esp_err_t app_mqtt_publish_discovery(const app_config_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (s_mqtt_client == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    build_topics();

    esp_err_t err = publish_discovery_sensor(
        "co2",
        "CO2",
        "carbon_dioxide",
        "ppm",
        "{{ value_json.co2_ppm }}");
    if (err != ESP_OK) {
        return err;
    }

    err = publish_discovery_sensor(
        "humidity",
        "Humidity",
        "humidity",
        "%",
        "{{ value_json.humidity_rh }}");
    if (err != ESP_OK) {
        return err;
    }

    err = publish_discovery_sensor(
        "battery",
        "Battery",
        "battery",
        "%",
        "{{ value_json.battery_pct }}");
    if (err != ESP_OK) {
        return err;
    }

    return publish_discovery_sensor(
        "battery_voltage",
        "Battery Voltage",
        "voltage",
        "V",
        "{{ value_json.battery_v }}");
}

esp_err_t app_mqtt_publish_state(const char *json_payload)
{
    if (json_payload == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (s_mqtt_client == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    int msg_id = esp_mqtt_client_publish(s_mqtt_client, s_state_topic, json_payload, 0, 1, 0);
    return msg_id < 0 ? ESP_FAIL : ESP_OK;
}
