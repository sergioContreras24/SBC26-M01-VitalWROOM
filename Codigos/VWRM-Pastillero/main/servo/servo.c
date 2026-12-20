#include <stdint.h>

#include "driver/ledc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "servo.h"

#define MAXIMUM_ANGLE_DEGREES 180
#define PWM_FREQUENCY_HZ 50
#define PWM_PERIOD_US 20000
#define PWM_RESOLUTION LEDC_TIMER_14_BIT
#define PWM_MAXIMUM_DUTY 16384
#define PWM_TIMER LEDC_TIMER_0
#define PWM_CHANNEL LEDC_CHANNEL_0
#define PWM_SPEED_MODE LEDC_LOW_SPEED_MODE

static const char *TAG = "SERVO";

static volatile bool servo_busy = false;

void servo_initialize(void)
{
    ESP_LOGI(TAG, "Configurando pin del servo...");

    ledc_timer_config_t timer_configuration = {
        .speed_mode = PWM_SPEED_MODE,
        .duty_resolution = PWM_RESOLUTION,
        .timer_num = PWM_TIMER,
        .freq_hz = PWM_FREQUENCY_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };

    if (ledc_timer_config(&timer_configuration) != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al configurar el timer del servo");
    }

    ledc_channel_config_t channel_configuration = {
        .gpio_num = CONFIG_SERVO_GPIO,
        .speed_mode = PWM_SPEED_MODE,
        .channel = PWM_CHANNEL,
        .timer_sel = PWM_TIMER,
        .duty = 0,
        .hpoint = 0,
    };

    if (ledc_channel_config(&channel_configuration) != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al configurar el canal del servo");
    }

    ESP_LOGI(TAG, "Pin del servo configurado");
}

static void set_duty(uint32_t duty)
{
    ledc_set_duty(PWM_SPEED_MODE, PWM_CHANNEL, duty);
    ledc_update_duty(PWM_SPEED_MODE, PWM_CHANNEL);
}

static void set_angle(uint8_t angle_degrees)
{
    if (angle_degrees > MAXIMUM_ANGLE_DEGREES) {
        angle_degrees = MAXIMUM_ANGLE_DEGREES;
    }

    uint32_t pulse_us =
        CONFIG_SERVO_PULSE_MIN_US +
        ((uint32_t)angle_degrees * (CONFIG_SERVO_PULSE_MAX_US - CONFIG_SERVO_PULSE_MIN_US)) / MAXIMUM_ANGLE_DEGREES;

    set_duty((pulse_us * PWM_MAXIMUM_DUTY) / PWM_PERIOD_US);
}

void servo_dispense_section(void)
{
    ESP_LOGI(TAG, "Avanzando una seccion de la bandeja...");

    servo_busy = true;

    for (uint8_t stroke = 0; stroke < CONFIG_SERVO_STROKES_PER_SECTION; stroke++) {
        set_angle(CONFIG_SERVO_PUSH_ANGLE);
        vTaskDelay(pdMS_TO_TICKS(CONFIG_SERVO_PUSH_TIME_MS));

        set_angle(CONFIG_SERVO_REST_ANGLE);
        vTaskDelay(pdMS_TO_TICKS(CONFIG_SERVO_RETURN_TIME_MS));
    }

    set_duty(0);

    servo_busy = false;
}

bool servo_is_busy(void)
{
    return servo_busy;
}
