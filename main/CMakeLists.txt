idf_component_register(
    SRCS
        "app_main.c"
        "app_config.c"
        "app_provisioning.c"
        "app_wifi.c"
        "app_mqtt.c"
        "app_sensors.c"
    INCLUDE_DIRS "include"
    REQUIRES nvs_flash esp_wifi esp_event mqtt driver
)
