#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi_default.h"
#include "nvs_flash.h"

#include "initialization.h"

#include "ble.h"
#include "button.h"
#include "led.h"
#include "mailbox.h"
#include "oled.h"
#include "ota.h"
#include "pill_dispenser.h"
#include "servo.h"
#include "storage.h"
#include "wifi.h"

static void initialize_nvs(void)
{
    esp_err_t result = nvs_flash_init();

    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }

    ESP_ERROR_CHECK(result);
}

static void initialize_network_stack(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
}

void system_initialize(void)
{
    initialize_nvs();
    storage_initialize();
    mailbox_initialize();
    initialize_network_stack();
    wifi_initialize();
    oled_initialize();
    servo_initialize();
    led_initialize();
    pill_dispenser_initialize();
    button_initialize();
    ota_initialize();
    ble_server_start();
}
