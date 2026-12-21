idf_component_register(
    SRCS
        "main.c"
        "Voice/voice.c"
        "Voice/voice_recognition.c"
        "Voice/voice_adapter.c"
        "Configuration/configuration.c"
        "WiFi/WiFi.c"
        "SPIFFS/spiffs.c"
        "MQTT/MQTT.c"
        "OTA/OTA.c"
        "BLE/ble.c"
        "Provisioning/provisioning.c"
        "PowerManagement/power_management.c"
    INCLUDE_DIRS
        "."
        "Voice"
        "Configuration"
        "WiFi"
        "SPIFFS"
        "MQTT"
        "OTA"
        "BLE"
        "Provisioning"
        "PowerManagement"
    PRIV_INCLUDE_DIRS "Voice/compat"

    REQUIRES
        driver esp_driver_i2s spiffs nvs_flash esp_wifi esp_event esp_netif
        esp_timer mqtt json esp_https_ota esp_http_client esp-tls app_update
        bt esp_http_server esp_pm mbedtls
    PRIV_REQUIRES
    EMBED_TXTFILES "server_certs/ca_cert.pem"
)
