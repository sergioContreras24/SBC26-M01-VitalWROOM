#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sdkconfig.h"

#include "led.h"

#define MICROSECONDS_PER_MILLISECOND 1000

static const char *TAG = "LED";

static esp_timer_handle_t blink_timer = NULL;
static bool blinking = false;
static bool led_on = false;

static void blink_timer_callback(void *argument)
{
    led_on = !led_on;
    gpio_set_level(CONFIG_STATUS_LED_GPIO, led_on);
}

void led_initialize(void)
{
    ESP_LOGI(TAG, "Configurando pin del LED...");

    gpio_config_t configuration = {
        .pin_bit_mask = 1ULL << CONFIG_STATUS_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&configuration);
    gpio_set_level(CONFIG_STATUS_LED_GPIO, 0);

    esp_timer_create_args_t timer_arguments = {
        .callback = blink_timer_callback,
        .name = "led_blink",
    };

    if (esp_timer_create(&timer_arguments, &blink_timer) != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al crear el timer del LED");
    }

    ESP_LOGI(TAG, "Pin del LED configurado");
}

void led_start_blinking(void)
{
    if (blinking || blink_timer == NULL) {
        return;
    }

    blinking = true;
    esp_timer_start_periodic(blink_timer, (uint64_t)CONFIG_LED_BLINK_PERIOD_MS * MICROSECONDS_PER_MILLISECOND);
}

void led_stop_blinking(void)
{
    if (blinking) {
        esp_timer_stop(blink_timer);
        blinking = false;
    }

    led_on = false;
    gpio_set_level(CONFIG_STATUS_LED_GPIO, 0);
}
