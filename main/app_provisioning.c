#include "app_provisioning.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"

#include "app_config.h"

static const char *TAG = "app_provisioning";
static httpd_handle_t s_httpd;

static void url_decode_inplace(char *str)
{
    char *src = str;
    char *dst = str;

    while (*src != '\0') {
        if (*src == '+') {
            *dst++ = ' ';
            src++;
            continue;
        }

        if (*src == '%' && isxdigit((unsigned char)src[1]) && isxdigit((unsigned char)src[2])) {
            char hex[3] = {src[1], src[2], '\0'};
            *dst++ = (char)strtol(hex, NULL, 16);
            src += 3;
            continue;
        }

        *dst++ = *src++;
    }

    *dst = '\0';
}

static bool form_get_value(const char *body, const char *key, char *out, size_t out_len)
{
    if (body == NULL || key == NULL || out == NULL || out_len == 0) {
        return false;
    }

    char buffer[512] = {0};
    strlcpy(buffer, body, sizeof(buffer));

    char *saveptr = NULL;
    for (char *pair = strtok_r(buffer, "&", &saveptr); pair != NULL; pair = strtok_r(NULL, "&", &saveptr)) {
        char *eq = strchr(pair, '=');
        if (eq == NULL) {
            continue;
        }

        *eq = '\0';
        char *pair_key = pair;
        char *pair_value = eq + 1;

        url_decode_inplace(pair_key);
        url_decode_inplace(pair_value);

        if (strcmp(pair_key, key) == 0) {
            strlcpy(out, pair_value, out_len);
            return true;
        }
    }

    return false;
}

static esp_err_t root_get_handler(httpd_req_t *req)
{
    const char *page =
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\"/>"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"/>"
        "<title>CO2 Sensor Setup</title></head><body>"
        "<h1>CO2 Sensor Setup</h1>"
        "<form method=\"POST\" action=\"/save\">"
        "<label>Wi-Fi SSID</label><br/>"
        "<input name=\"wifi_ssid\" maxlength=\"31\" required/><br/>"
        "<label>Wi-Fi Password</label><br/>"
        "<input name=\"wifi_pass\" type=\"password\" maxlength=\"63\"/><br/>"
        "<label>MQTT Host</label><br/>"
        "<input name=\"mqtt_host\" maxlength=\"63\" required/><br/>"
        "<label>MQTT Port</label><br/>"
        "<input name=\"mqtt_port\" type=\"number\" value=\"1883\"/><br/>"
        "<label>MQTT Username</label><br/>"
        "<input name=\"mqtt_user\" maxlength=\"63\"/><br/>"
        "<label>MQTT Password</label><br/>"
        "<input name=\"mqtt_pass\" type=\"password\" maxlength=\"63\"/><br/><br/>"
        "<button type=\"submit\">Save</button>"
        "</form></body></html>";

    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static void restart_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
}

static esp_err_t save_post_handler(httpd_req_t *req)
{
    char body[512] = {0};
    int total_len = req->content_len;
    if (total_len <= 0 || total_len >= (int)sizeof(body)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }

    int received = httpd_req_recv(req, body, total_len);
    if (received <= 0) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to read body");
        return ESP_FAIL;
    }
    body[received] = '\0';

    app_config_t cfg;
    app_config_set_defaults(&cfg);

    form_get_value(body, "wifi_ssid", cfg.wifi_ssid, sizeof(cfg.wifi_ssid));
    form_get_value(body, "wifi_pass", cfg.wifi_pass, sizeof(cfg.wifi_pass));
    form_get_value(body, "mqtt_host", cfg.mqtt_host, sizeof(cfg.mqtt_host));

    char port_str[8] = {0};
    if (form_get_value(body, "mqtt_port", port_str, sizeof(port_str))) {
        cfg.mqtt_port = (uint16_t)atoi(port_str);
        if (cfg.mqtt_port == 0) {
            cfg.mqtt_port = 1883;
        }
    }

    form_get_value(body, "mqtt_user", cfg.mqtt_user, sizeof(cfg.mqtt_user));
    form_get_value(body, "mqtt_pass", cfg.mqtt_pass, sizeof(cfg.mqtt_pass));

    if (!app_config_is_valid(&cfg)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing required fields");
        return ESP_FAIL;
    }

    if (!app_config_save(&cfg)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to save config");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "text/plain");
    httpd_resp_send(req, "Saved. Rebooting...", HTTPD_RESP_USE_STRLEN);

    xTaskCreate(restart_task, "restart_task", 2048, NULL, 5, NULL);
    return ESP_OK;
}

static void start_http_server(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;

    if (httpd_start(&s_httpd, &config) != ESP_OK) {
        ESP_LOGW(TAG, "http server start failed");
        return;
    }

    httpd_uri_t root = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = root_get_handler,
        .user_ctx = NULL,
    };

    httpd_uri_t save = {
        .uri = "/save",
        .method = HTTP_POST,
        .handler = save_post_handler,
        .user_ctx = NULL,
    };

    httpd_register_uri_handler(s_httpd, &root);
    httpd_register_uri_handler(s_httpd, &save);
}

static void build_ap_ssid(char *ssid, size_t len)
{
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(ssid, len, "CO2-%02X%02X%02X", mac[3], mac[4], mac[5]);
}

void app_provisioning_start(void)
{
    ESP_LOGI(TAG, "starting provisioning mode");

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "netif init failed: %s", esp_err_to_name(err));
        return;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "event loop init failed: %s", esp_err_to_name(err));
        return;
    }

    esp_netif_create_default_wifi_ap();

    wifi_init_config_t wifi_init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&wifi_init_cfg);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "wifi init failed: %s", esp_err_to_name(err));
        return;
    }

    char ssid[16] = {0};
    build_ap_ssid(ssid, sizeof(ssid));

    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.ap.ssid, ssid, sizeof(wifi_config.ap.ssid) - 1);
    wifi_config.ap.ssid_len = strlen(ssid);
    wifi_config.ap.max_connection = 4;
    wifi_config.ap.authmode = WIFI_AUTH_OPEN;

    err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "wifi set mode failed: %s", esp_err_to_name(err));
        return;
    }

    err = esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "wifi set config failed: %s", esp_err_to_name(err));
        return;
    }

    err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "wifi start failed: %s", esp_err_to_name(err));
        return;
    }

    start_http_server();

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
