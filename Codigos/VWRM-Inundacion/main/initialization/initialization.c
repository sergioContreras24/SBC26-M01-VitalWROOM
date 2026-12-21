#include "esp_event.h"
#include "esp_netif.h"
#include "esp_pm.h"
#include "esp_wifi_default.h"
#include "nvs_flash.h"

#include "initialization.h"

#include "mailbox.h"
#include "storage.h"
#include "wifi.h"

#define CPU_FREQUENCY_MHZ 80

static void initialize_nvs(void)
{
    esp_err_t result = nvs_flash_init();

    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }

    ESP_ERROR_CHECK(result);
}

static void initialize_power_management(void)
{
    esp_pm_config_t configuration = {
        .max_freq_mhz = CPU_FREQUENCY_MHZ,
        .min_freq_mhz = CPU_FREQUENCY_MHZ,
        .light_sleep_enable = false,
    };

    esp_pm_configure(&configuration);
}

void system_initialize(void)
{
    initialize_power_management();
    initialize_nvs();
    storage_initialize();
    mailbox_initialize();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_initialize();
}
