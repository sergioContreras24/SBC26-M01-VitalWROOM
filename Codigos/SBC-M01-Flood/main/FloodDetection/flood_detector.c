#include "flood_detector.h"
#include "ble.h"
#include "WiFi.h"
#include "MQTT.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static const char *LOG_SOURCE = "INUNDACION";

#define BATTERY_ADC_CHANNEL ADC_CHANNEL_0
#define BATTERY_ADC_ATTENUATION ADC_ATTEN_DB_12
#define BATTERY_VOLTAGE_DIVIDER 2.0f
#define BATTERY_MINIMUM_MILLIVOLTS 3300
#define BATTERY_MAXIMUM_MILLIVOLTS 4200

RTC_DATA_ATTR int night_start_hour = 22;
RTC_DATA_ATTR int night_end_hour = 7;

static RTC_DATA_ATTR struct {
    uint64_t pending_count;
    bool first_pending_water_state;
    bool last_observed_wet;
    bool has_observation;
    bool confirmed_wet;
} flood_state;

static portMUX_TYPE flood_state_lock = portMUX_INITIALIZER_UNLOCKED;
static bool entering_sleep;

#define FLOOD_RETRY_INTERVAL_MICROSECONDS 30000000ULL

void configure_water_sensor(void) {
    ESP_ERROR_CHECK(rtc_gpio_deinit(WATER_SENSOR_PIN));

    gpio_config_t sensor_configuration = {.pin_bit_mask = (1ULL << WATER_SENSOR_PIN),
                                          .mode = GPIO_MODE_INPUT,
                                          .pull_up_en = GPIO_PULLUP_DISABLE,
                                          .pull_down_en = GPIO_PULLDOWN_DISABLE,
                                          .intr_type = GPIO_INTR_DISABLE};

    ESP_ERROR_CHECK(gpio_config(&sensor_configuration));
}

static bool is_water_detected(void) {
    int first_reading = gpio_get_level(WATER_SENSOR_PIN);

    vTaskDelay(pdMS_TO_TICKS(20));

    int second_reading = gpio_get_level(WATER_SENSOR_PIN);

    return (first_reading == 0 && second_reading == 0);
}

static void record_water_state_locked(bool water_detected) {
    if (!flood_state.has_observation || water_detected != flood_state.last_observed_wet) {
        if (flood_state.pending_count == 0) {
            flood_state.first_pending_water_state = water_detected;
        }
        flood_state.pending_count++;
        flood_state.last_observed_wet = water_detected;
        flood_state.has_observation = true;
    }
}

bool sample_and_record_water_state(void) {
    bool water_detected = is_water_detected();

    portENTER_CRITICAL(&flood_state_lock);
    if (!entering_sleep) {
        record_water_state_locked(water_detected);
    }
    portEXIT_CRITICAL(&flood_state_lock);
    return water_detected;
}

bool get_pending_water_state(bool *water_detected) {
    portENTER_CRITICAL(&flood_state_lock);
    bool has_pending = flood_state.pending_count > 0;
    if (has_pending && water_detected != NULL) {
        *water_detected = flood_state.first_pending_water_state;
    }
    portEXIT_CRITICAL(&flood_state_lock);
    return has_pending;
}

void confirm_pending_water_state(void) {
    portENTER_CRITICAL(&flood_state_lock);
    if (flood_state.pending_count > 0) {
        flood_state.confirmed_wet = flood_state.first_pending_water_state;
        flood_state.first_pending_water_state = !flood_state.first_pending_water_state;
        flood_state.pending_count--;
    }
    portEXIT_CRITICAL(&flood_state_lock);
}

bool is_night_time(void) {
    time_t current_timestamp;
    struct tm current_time_information;

    time(&current_timestamp);
    localtime_r(&current_timestamp, &current_time_information);

    if (current_time_information.tm_year < (2024 - 1900)) {
        ESP_LOGW(LOG_SOURCE, "Reloj no sincronizado aun. Asumiendo modo alerta por seguridad.");
        return true;
    }

    int current_hour = current_time_information.tm_hour;

    if (night_start_hour > night_end_hour) {
        return (current_hour >= night_start_hour || current_hour < night_end_hour);
    } else {
        return (current_hour >= night_start_hour && current_hour < night_end_hour);
    }
}

uint8_t get_battery_percentage(void) {
    adc_oneshot_unit_handle_t adc_unit_handle = NULL;
    adc_oneshot_unit_init_cfg_t unit_configuration = {.unit_id = ADC_UNIT_1};

    if (adc_oneshot_new_unit(&unit_configuration, &adc_unit_handle) != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "Error al iniciar el conversor ADC para leer la bateria");
        return 0;
    }

    adc_oneshot_chan_cfg_t channel_configuration = {.bitwidth = ADC_BITWIDTH_DEFAULT,
                                                    .atten = BATTERY_ADC_ATTENUATION};

    if (adc_oneshot_config_channel(adc_unit_handle, BATTERY_ADC_CHANNEL, &channel_configuration) != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "Error al configurar el canal ADC de la bateria");
        adc_oneshot_del_unit(adc_unit_handle);
        return 0;
    }

    int raw_sum = 0;
    int valid_samples = 0;

    for (int sample_index = 0; sample_index < 10; sample_index++) {
        int raw_value = 0;
        if (adc_oneshot_read(adc_unit_handle, BATTERY_ADC_CHANNEL, &raw_value) == ESP_OK) {
            raw_sum += raw_value;
            valid_samples++;
        }
    }

    adc_oneshot_del_unit(adc_unit_handle);

    if (valid_samples == 0) {
        return 0;
    }

    int average_raw_value = raw_sum / valid_samples;
    float pin_millivolts = (average_raw_value / 4095.0f) * 3300.0f;
    int battery_millivolts = (int)(pin_millivolts * BATTERY_VOLTAGE_DIVIDER);

    if (battery_millivolts >= BATTERY_MAXIMUM_MILLIVOLTS) {
        return 100;
    }

    if (battery_millivolts <= BATTERY_MINIMUM_MILLIVOLTS) {
        return 0;
    }

    int percentage = ((battery_millivolts - BATTERY_MINIMUM_MILLIVOLTS) * 100) /
                     (BATTERY_MAXIMUM_MILLIVOLTS - BATTERY_MINIMUM_MILLIVOLTS);

    return (uint8_t)percentage;
}

void get_formatted_current_time(char *buffer, size_t buffer_capacity) {
    time_t now;
    struct tm local_time_information;
    time(&now);
    localtime_r(&now, &local_time_information);

    if (local_time_information.tm_year < (2024 - 1900)) {
        snprintf(buffer, buffer_capacity, "SIN_HORA");
    } else {
        strftime(buffer, buffer_capacity, "%d/%m %H:%M:%S", &local_time_information);
    }
}

void enter_flood_deep_sleep(void) {
    while (bluetooth_client_connected) {
        ESP_LOGI(LOG_SOURCE, "Esperando a que finalice la configuracion por Bluetooth...");
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    portENTER_CRITICAL(&flood_state_lock);
    bool already_entering_sleep = entering_sleep;
    entering_sleep = true;
    portEXIT_CRITICAL(&flood_state_lock);
    if (already_entering_sleep) {
        return;
    }

    bluetooth_server_deinitialize();

    bool water_detected = is_water_detected();
    portENTER_CRITICAL(&flood_state_lock);
    record_water_state_locked(water_detected);
    bool monitor_or_retry = water_detected || flood_state.confirmed_wet || flood_state.pending_count > 0;
    portEXIT_CRITICAL(&flood_state_lock);

    if (monitor_or_retry) {
        ESP_LOGI(LOG_SOURCE, "Revisando inundacion o reintentando envio en 30 segundos.");
        ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(FLOOD_RETRY_INTERVAL_MICROSECONDS));
    }
    if (!water_detected) {
        ESP_LOGI(LOG_SOURCE, "Sensor seco. Despertar por agua en GPIO27.");
        ESP_ERROR_CHECK(rtc_gpio_pullup_dis(WATER_SENSOR_PIN));
        ESP_ERROR_CHECK(rtc_gpio_pulldown_dis(WATER_SENSOR_PIN));
        ESP_ERROR_CHECK(esp_sleep_enable_ext0_wakeup(WATER_SENSOR_PIN, 0));
    }
    esp_deep_sleep_start();
}

void flood_detector_run(void) {
    configure_water_sensor();

    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED) {
        bluetooth_server_start();
    }

    sample_and_record_water_state();
    start_flood_monitoring();
    wifi_start_with_saved_configuration();
}
