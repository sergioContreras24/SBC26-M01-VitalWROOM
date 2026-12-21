#include <stdbool.h>
#include <stdio.h>
#include "nvs_flash.h"
#include "esp_spiffs.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "spiffs.h"
#include "WiFi.h"
#include "OTA.h"
#include "ble.h"
#include "power_management.h"
#include "configuration.h"

void configuration_persistent_storage(void) {
    esp_err_t return_status = nvs_flash_init();
    if (return_status == ESP_ERR_NVS_NO_FREE_PAGES || return_status == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        return_status = nvs_flash_init();
    }
    ESP_ERROR_CHECK(return_status);
}

void configuration_flash_storage(void) {
    esp_vfs_spiffs_conf_t flash_storage_settings = {"/spiffs", NULL, 4, true};
    esp_vfs_spiffs_register(&flash_storage_settings);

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

void configuration_power_management(void) {

    configure_power_management();
}

void configuration_bluetooth(void) {

    configure_bluetooth();
}

void configuration_ota(void) {

    configure_ota();
}
