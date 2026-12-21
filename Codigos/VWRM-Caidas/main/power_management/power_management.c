#include <stdbool.h>
#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_wifi.h"
#include "sdkconfig.h"
#include "power_management.h"

static const char *LOG_SOURCE = "CONSUMO";

#if CONFIG_PM_ENABLE
static esp_pm_lock_handle_t lock_sleep = NULL;
static esp_pm_lock_handle_t frequency_lock = NULL;
#endif

void power_management_initialize(void)
{
    ESP_LOGI(LOG_SOURCE, "Configurando gestion de consumo...");

#if CONFIG_PM_ENABLE
    bool light_sleep = false;
#ifdef CONFIG_AHORRO_LIGHT_SLEEP

#if CONFIG_USJ_NO_AUTO_LS_ON_CONNECTION
    light_sleep = true;
#else
    light_sleep = !usb_serial_jtag_is_connected();
#endif
#endif

    esp_pm_config_t settings = {
        .max_freq_mhz = CONFIG_AHORRO_CPU_MAX_MHZ,
        .min_freq_mhz = CONFIG_AHORRO_CPU_MIN_MHZ,
        .light_sleep_enable = light_sleep,
    };

    if (esp_pm_configure(&settings) != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "No se ha podido configurar la gestion de consumo");

        return;
    }

    esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "sin_sleep", &lock_sleep);
    esp_pm_lock_create(ESP_PM_APB_FREQ_MAX, 0, "freq_max", &frequency_lock);

    ESP_LOGI(LOG_SOURCE, "CPU %d-%d MHz, light sleep automatico %s", CONFIG_AHORRO_CPU_MIN_MHZ, CONFIG_AHORRO_CPU_MAX_MHZ,
             light_sleep ? "habilitado" : "deshabilitado");
#else
    ESP_LOGW(LOG_SOURCE, "PM_ENABLE desactivado: solo se aplica la frecuencia fija de la CPU");
#endif
}

void power_management_enable_wifi_saving(void)
{

    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
}

void power_management_prevent_sleep(bool prevent)
{
#if CONFIG_PM_ENABLE
    if (lock_sleep == NULL || frequency_lock == NULL) {

        return;
    }

    if (prevent) {
        esp_pm_lock_acquire(lock_sleep);
        esp_pm_lock_acquire(frequency_lock);
    } else {
        esp_pm_lock_release(frequency_lock);
        esp_pm_lock_release(lock_sleep);
    }
#endif
}
