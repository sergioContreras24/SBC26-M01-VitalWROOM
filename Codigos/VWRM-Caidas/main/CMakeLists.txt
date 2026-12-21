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
        "battery/battery.c"
        "mpu6050/mpu6050.c"
        "fall_detection/fall_detector.c"
        "fall_detection/fall_detection.c"
        "fall_detection/fall_alerts.c"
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
        "battery"
        "mpu6050"
        "fall_detection"
    REQUIRES
        esp_driver_i2c esp_driver_gpio esp_hw_support spiffs nvs_flash esp_wifi esp_event
        esp_netif esp_timer mqtt json mbedtls esp_https_ota esp_http_client esp-tls app_update esp_app_format
        bt esp_pm esp_adc esp_driver_usb_serial_jtag lwip
)
