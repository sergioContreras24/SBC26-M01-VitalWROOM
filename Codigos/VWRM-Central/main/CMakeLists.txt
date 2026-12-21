idf_component_register(
    SRCS
        "main.c"
        "application/node_manager.c"
        "initialization/initialization.c"
        "storage/storage.c"
        "ble/ble.c"
        "wifi/wifi.c"
        "thingsboard/thingsboard.c"
        "ota/ota.c"
        "sensors/hygrometer.c"
        "sensors/iaq_core.c"
        "sensors/light_sensor.c"
        "sensors/power_monitor.c"
        "display/oled.c"
    INCLUDE_DIRS
        "."
        "application"
        "initialization"
        "storage"
        "ble"
        "wifi"
        "thingsboard"
        "ota"
        "sensors"
        "display"
    REQUIRES
        driver esp_adc spiffs nvs_flash esp_wifi esp_event esp_netif
        esp_timer esp_http_server mqtt json esp_https_ota app_update esp_pm
        bt mbedtls ssd1306
    EMBED_TXTFILES
        "server_certs/ca_cert.pem"
    EMBED_FILES
        "wifi/logo_etsisi.png"
)
