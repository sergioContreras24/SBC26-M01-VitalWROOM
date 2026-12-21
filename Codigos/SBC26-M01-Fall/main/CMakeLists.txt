idf_component_register(
    SRCS "main.c"
         "Configuration/configuration.c"
         "WiFi/WiFi.c"
         "SPIFFS/spiffs.c"
         "MQTT/MQTT.c"
         "OTA/OTA.c"
         "BLE/ble.c"
         "Provisioning/provisioning.c"
         "PowerManagement/power_management.c"
         "Battery/battery.c"
         "MPU6050/mpu6050.c"
         "FallDetection/fall_detector.c"
         "FallDetection/fall_detection.c"
         "FallDetection/fall_alerts.c"
    INCLUDE_DIRS
        "."
        "Configuration"
        "WiFi"
        "SPIFFS"
        "MQTT"
        "OTA"
        "BLE"
                 "Provisioning" "PowerManagement" "Battery" "MPU6050" "FallDetection"

    REQUIRES
        esp_driver_i2c esp_driver_gpio esp_hw_support spiffs nvs_flash esp_wifi esp_event
        esp_netif esp_timer
             mqtt json mbedtls esp_https_ota esp_http_client app_update esp_app_format
             bt esp_http_server esp_pm esp_adc esp_driver_usb_serial_jtag lwip
)
