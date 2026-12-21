idf_component_register(
    SRCS
        "main.c"
        "Configuration/configuration.c"
        "WIFI/WiFi.c"
        "SPIFFS/spiffs.c"
        "MQTT/MQTT.c"
        "OTA/OTA.c"
        "FloodDetection/flood_detector.c"
        "BLE/ble.c"
        "Provisioning/provisioning.c"
    INCLUDE_DIRS
        "."
        "Configuration"
        "SPIFFS"
        "WIFI"
        "MQTT"
        "OTA"
        "FloodDetection"
        "BLE"
        "Provisioning"
    PRIV_INCLUDE_DIRS

    REQUIRES
        driver esp_adc spiffs nvs_flash esp_wifi esp_event esp_netif
        mqtt json esp_https_ota app_update esp_pm bt esp_http_server
        esp_timer
    PRIV_REQUIRES
    EMBED_TXTFILES
        "server_certs/ca_cert.pem"
)
