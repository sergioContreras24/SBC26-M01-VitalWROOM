#include <stdbool.h>
#include <stdio.h>
#include "nvs_flash.h"
#include "esp_spiffs.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "spiffs.h"
#include "WiFi.h"
#include "configuration.h"

void configuration_persistent_storage(void) {
    esp_err_t initialization_result = nvs_flash_init();

    if (initialization_result == ESP_ERR_NVS_NO_FREE_PAGES ||
        initialization_result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        initialization_result = nvs_flash_init();
    }

    ESP_ERROR_CHECK(initialization_result);
}

void configuration_flash_storage(void) {
    esp_vfs_spiffs_conf_t spiffs_configuration = {
        .base_path = "/spiffs", .partition_label = NULL, .max_files = 2, .format_if_mount_failed = true};

    esp_vfs_spiffs_register(&spiffs_configuration);
    create_configuration_file();
}

void configuration_wifi(void) {
    wifi_init();
    wifi_register_event_handler();
}

void configuration_events(void) {
    esp_event_loop_create_default();
}

void configuration_network(void) {
    esp_netif_init();
}

void configuration_network_interface(void) {
    esp_netif_create_default_wifi_sta();
}

void configuration_init(void) {
    configuration_persistent_storage();
    configuration_flash_storage();

    configuration_network();
    configuration_events();
    configuration_network_interface();

    configuration_wifi();
}
