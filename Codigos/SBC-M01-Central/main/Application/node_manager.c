#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "configuration.h"
#include "OTA.h"
#include "BLE.h"
#include "wifi.h"
#include "mqtt.h"
#include "hygrometer.h"
#include "iaq_core.h"
#include "light_sensor.h"
#include "power_monitor.h"
#include "OLED.h"
#include "node_manager.h"

#define ENVIRONMENT_SENSORS_PERIOD_MILLISECONDS 10000
#define ANALOG_SENSORS_PERIOD_MILLISECONDS 2000

static const char *LOG_SOURCE = "NODO_CENTRAL";

static float current_temperature_celsius = 22.0f;
static float current_humidity_percentage = 50.0f;
static float current_carbon_dioxide_percentage = 0.0f;
static float current_organic_compounds_percentage = 0.0f;
static uint8_t current_light_percentage = 50;
static bool previous_night_sleep_state = false;
static int last_update_day_of_year = -1;

static void refresh_display_and_sync_sleep(void) {
    environmental_thresholds_t thresholds = mqtt_get_thresholds();

    display_update(current_temperature_celsius, current_humidity_percentage,
                   current_carbon_dioxide_percentage, current_organic_compounds_percentage,
                   current_light_percentage, power_monitor_get_source(), wifi_is_connected(),
                   wifi_is_access_point_active(), &thresholds);

    bool current_night_sleep = display_is_night_sleep_active();
    if (current_night_sleep != previous_night_sleep_state) {
        previous_night_sleep_state = current_night_sleep;
        mqtt_notify_night_sleep_state(current_night_sleep);
    }
}

static void check_daily_scheduled_ota(void) {
    time_t now = 0;
    struct tm local_time_information = {0};
    time(&now);
    localtime_r(&now, &local_time_information);

    if (local_time_information.tm_year >= (2024 - 1900) && local_time_information.tm_hour == 23 &&
        local_time_information.tm_min == 59 && last_update_day_of_year != local_time_information.tm_yday) {
        ESP_LOGI(LOG_SOURCE, "Ejecutando comprobacion diaria programada de OTA (23:59)...");
        if (mqtt_request_firmware_update()) {
            last_update_day_of_year = local_time_information.tm_yday;
        }
    }
}

static void environment_sensors_task(void *parameter) {
    air_quality_data_t air_quality_reading;

    while (1) {
        if (hygrometer_read_data(&current_temperature_celsius, &current_humidity_percentage) != ESP_OK) {
            ESP_LOGW(LOG_SOURCE, "Lectura fallida en Pmod HYGRO; conservando ultimo valor valido");
        }

        if (air_quality_read_data(&air_quality_reading) == ESP_OK) {
            current_carbon_dioxide_percentage = air_quality_reading.carbon_dioxide_percentage;
            current_organic_compounds_percentage = air_quality_reading.volatile_organic_compounds_percentage;
        }

        mqtt_update_sensor_telemetry(current_temperature_celsius, current_humidity_percentage,
                                     current_carbon_dioxide_percentage, current_organic_compounds_percentage);

        refresh_display_and_sync_sleep();
        check_daily_scheduled_ota();

        vTaskDelay(pdMS_TO_TICKS(ENVIRONMENT_SENSORS_PERIOD_MILLISECONDS));
    }
}

static void analog_sensors_task(void *parameter) {
    while (1) {
        light_sensor_read_percentage(&current_light_percentage);

        bool transitioned_to_battery = false;
        power_monitor_update(&transitioned_to_battery);

        mqtt_update_analog_telemetry(current_light_percentage, power_monitor_get_source_string(),
                                     power_monitor_get_battery_voltage(),
                                     power_monitor_get_battery_percentage());

        if (transitioned_to_battery) {
            mqtt_publish_telemetry_immediately();
        }

        refresh_display_and_sync_sleep();

        vTaskDelay(pdMS_TO_TICKS(ANALOG_SENSORS_PERIOD_MILLISECONDS));
    }
}

static void configure_local_timezone(void) {
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
}

void node_manager_initialize(void) {
    ESP_LOGI(LOG_SOURCE, "====== Arrancando Nodo Central VWRM (%s) ======", FIRMWARE_VERSION);

    configure_local_timezone();
    firmware_update_check_rollback();
    configuration_initialize();

    hygrometer_initialize();
    light_sensor_initialize();
    power_monitor_initialize();
    display_initialize();

    bluetooth_server_initialize();
    refresh_display_and_sync_sleep();
}

void node_manager_start(void) {
    wifi_start_with_saved_configuration();

    xTaskCreate(environment_sensors_task, "environment_sensors_task", 4096, NULL, 5, NULL);
    xTaskCreate(analog_sensors_task, "analog_sensors_task", 4096, NULL, 6, NULL);
}
