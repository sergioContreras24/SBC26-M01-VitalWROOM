#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "door.h"

#include "ble.h"
#include "clock.h"
#include "night_schedule.h"
#include "wifi.h"

#define DOOR_SENSOR_PIN GPIO_NUM_4
#define SENSOR_DEBOUNCE_MS 20
#define BLUETOOTH_POLL_MS 1000
#define DOOR_CLOSING_POLL_MS 250
#define SLEEP_PREPARATION_MS 50
#define MICROSECONDS_PER_SECOND 1000000ULL
#define MICROSECONDS_PER_MINUTE (60ULL * MICROSECONDS_PER_SECOND)

static const char *TAG = "PUERTA";

static void configure_door_sensor(void)
{
    gpio_hold_dis(DOOR_SENSOR_PIN);
    gpio_deep_sleep_hold_dis();

    gpio_config_t configuration = {
        .pin_bit_mask = (1ULL << DOOR_SENSOR_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    gpio_config(&configuration);
}

bool door_is_open(void)
{
    int first_reading = gpio_get_level(DOOR_SENSOR_PIN);

    vTaskDelay(pdMS_TO_TICKS(SENSOR_DEBOUNCE_MS));

    int second_reading = gpio_get_level(DOOR_SENSOR_PIN);

    return first_reading == 1 && second_reading == 1;
}

void door_enter_deep_sleep(void)
{
    while (ble_is_phone_connected()) {
        ESP_LOGI(TAG, "Esperando a que finalice la configuracion por Bluetooth...");
        vTaskDelay(pdMS_TO_TICKS(BLUETOOTH_POLL_MS));
    }

    while (door_is_open()) {
        vTaskDelay(pdMS_TO_TICKS(DOOR_CLOSING_POLL_MS));
    }

    ble_server_stop();

    uint64_t sleep_microseconds = (uint64_t)CONFIG_MAILBOX_WAKE_INTERVAL_MIN * MICROSECONDS_PER_MINUTE;
    int seconds_until_night = night_schedule_seconds_until_night();

    if (seconds_until_night == NO_DAYTIME_SLEEP) {
        ESP_LOGI(TAG, "Puerta CERRADA. Configurando despertar por apertura y entrando en Deep Sleep...");
        esp_deep_sleep_enable_gpio_wakeup(1ULL << DOOR_SENSOR_PIN, ESP_GPIO_WAKEUP_GPIO_HIGH);
    } else {
        ESP_LOGI(TAG, "Modo solo noche: sin despertar por la puerta hasta que empiece la noche (%d s).", seconds_until_night);

        if ((uint64_t)seconds_until_night * MICROSECONDS_PER_SECOND < sleep_microseconds) {
            sleep_microseconds = (uint64_t)seconds_until_night * MICROSECONDS_PER_SECOND;
        }
    }

    esp_sleep_enable_timer_wakeup(sleep_microseconds);

    gpio_hold_en(DOOR_SENSOR_PIN);
    gpio_deep_sleep_hold_en();

    vTaskDelay(pdMS_TO_TICKS(SLEEP_PREPARATION_MS));
    esp_deep_sleep_start();
}

void door_start(void)
{
    configure_door_sensor();
    clock_configure_time_zone();

    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED) {
        ble_server_start();
    }

    wifi_start_with_saved_configuration();
}
