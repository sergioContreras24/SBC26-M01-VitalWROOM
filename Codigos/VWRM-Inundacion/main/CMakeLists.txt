idf_component_register(
    SRCS
        "main.c"
        "initialization/initialization.c"
        "storage/storage.c"
        "mailbox/mailbox.c"
        "wifi/wifi.c"
        "thingsboard/thingsboard.c"
        "flood_detection/flood_detector.c"
        "ble/ble.c"
        "ota/ota.c"
    INCLUDE_DIRS
        "."
        "common"
        "initialization"
        "storage"
        "mailbox"
        "wifi"
        "thingsboard"
        "flood_detection"
        "ble"
        "ota"
    REQUIRES
        driver esp_adc spiffs nvs_flash esp_wifi esp_event esp_netif esp_timer esp_pm
        mqtt json esp_https_ota esp_http_client esp-tls app_update bt lwip
    EMBED_TXTFILES
        "server_certs/ca_cert.pem"
)
