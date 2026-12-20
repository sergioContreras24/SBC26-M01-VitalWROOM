#include <stdint.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sdkconfig.h"

#include "button.h"

#include "pill_dispenser.h"

#define DEBOUNCE_TIME_US 300000

static const char *TAG = "BOTON";

static volatile int64_t last_press_time_us = 0;

static void IRAM_ATTR button_interrupt_handler(void *argument)
{
    int64_t now_us = esp_timer_get_time();

    if (now_us - last_press_time_us < DEBOUNCE_TIME_US) {
        return;
    }

    last_press_time_us = now_us;
    pill_dispenser_confirm_from_isr();
}

void button_initialize(void)
{
    ESP_LOGI(TAG, "Configurando pin del boton...");

    gpio_config_t configuration = {
        .pin_bit_mask = 1ULL << CONFIG_CONFIRM_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&configuration);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(CONFIG_CONFIRM_BUTTON_GPIO, button_interrupt_handler, NULL);

    ESP_LOGI(TAG, "Pin del boton configurado");
}

bool button_is_pressed(void)
{
    return gpio_get_level(CONFIG_CONFIRM_BUTTON_GPIO) == 0;
}
