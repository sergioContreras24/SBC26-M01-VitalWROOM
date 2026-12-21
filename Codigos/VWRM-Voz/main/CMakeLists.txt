idf_component_register(
    SRCS
        "main.c"
        "initialization/initialization.c"
        "storage/storage.c"
        "mailbox/mailbox.c"
        "wifi/wifi.c"
        "thingsboard/thingsboard.c"
        "ble/ble.c"
        "ota/ota.c"
        "power_management/power_management.c"
        "voice/voice.c"
        "voice/voice_recognition.c"
        "voice/voice_adapter.c"
    INCLUDE_DIRS
        "."
        "common"
        "initialization"
        "storage"
        "mailbox"
        "wifi"
        "thingsboard"
        "ble"
        "ota"
        "power_management"
        "voice"
    PRIV_INCLUDE_DIRS
        "voice/compat"
    REQUIRES
        driver esp_driver_i2s spiffs nvs_flash esp_wifi esp_event esp_netif
        esp_timer mqtt json esp_https_ota esp_http_client esp-tls app_update
        bt esp_pm mbedtls lwip
    EMBED_TXTFILES
        "server_certs/ca_cert.pem"
)
