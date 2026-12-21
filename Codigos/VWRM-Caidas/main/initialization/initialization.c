#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"

#include "initialization.h"

#include "battery.h"
#include "ble.h"
#include "fall_alerts.h"
#include "mailbox.h"
#include "power_management.h"
#include "storage.h"
#include "wifi.h"
#include "esp_wifi.h"

static void initialize_nvs(void)
{
    esp_err_t result = nvs_flash_init();

    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }

    ESP_ERROR_CHECK(result);
}

void system_initialize(void)
{
    initialize_nvs();
    ESP_ERROR_CHECK(initialize_alert_queue());

    storage_initialize();
    mailbox_initialize();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_initialize();
    battery_initialize();
    ble_server_start();
    power_management_initialize();
}
