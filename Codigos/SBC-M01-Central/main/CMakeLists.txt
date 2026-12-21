idf_component_register(
    SRCS
        "main.c"
        "Application/node_manager.c"
        "configuration/configuration.c"
        "SPIFFS/spiffs.c"
        "BLE/BLE.c"
        "WIFI/wifi.c"
        "MQTT/mqtt.c"
        "OTA/OTA.c"
        "SENSORS/hygrometer.c"
        "SENSORS/iaq_core.c"
        "SENSORS/light_sensor.c"
        "SENSORS/power_monitor.c"
        "DISPLAY/OLED.c"
    INCLUDE_DIRS
        "."
        "Application"
        "configuration"
        "SPIFFS"
        "BLE"
        "WIFI"
        "MQTT"
        "OTA"
        "SENSORS"
        "DISPLAY"
    PRIV_INCLUDE_DIRS

    REQUIRES
        driver esp_adc spiffs nvs_flash esp_wifi esp_event esp_netif
        esp_timer esp_http_server mqtt json esp_https_ota app_update esp_pm
        bt mbedtls ssd1306
    PRIV_REQUIRES
    EMBED_TXTFILES
        "server_certs/ca_cert.pem"
    EMBED_FILES
        "WIFI/logo_etsisi.png"
)
