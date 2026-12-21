#include <stdbool.h>
#include <math.h>
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_adc/adc_oneshot.h"
#include "configuration.h"
#include "wifi.h"
#include "power_monitor.h"

#define POWER_SAMPLE_COUNT 4
#define ANALOG_MAXIMUM_VALUE 4095.0f
#define REFERENCE_VOLTAGE 3.3f
#define BATTERY_DIVIDER_RATIO 2.0f
#define BATTERY_MIN_VOLTAGE 3.00f
#define BATTERY_MAX_VOLTAGE 4.05f

static const char *LOG_SOURCE = "MONITOR_ENERGIA";

static power_source_t current_power_source = POWER_SOURCE_MAINS;
static bool power_management_initialized = false;
static bool software_battery_override = false;
static float latest_battery_voltage = 3.60f;
static uint8_t latest_battery_percentage = 60;

static void apply_power_management_profile(power_source_t source) {
    esp_pm_config_t power_management_configuration;

    if (source == POWER_SOURCE_MAINS) {
        power_management_configuration.max_freq_mhz = 160;
        power_management_configuration.min_freq_mhz = 80;
        power_management_configuration.light_sleep_enable = false;
        ESP_LOGI(LOG_SOURCE, "Perfil energetico: RED_ELECTRICA (80-160 MHz, Light Sleep OFF)");
    } else {
        power_management_configuration.max_freq_mhz = 80;
        power_management_configuration.min_freq_mhz = 80;

        power_management_configuration.light_sleep_enable = !wifi_is_access_point_active();
        ESP_LOGW(LOG_SOURCE, "Perfil energetico: BATERIA_BACKUP (80 MHz, SoftAP=%s)",
                 wifi_is_access_point_active() ? "ON" : "OFF");
    }

    esp_err_t configuration_result = esp_pm_configure(&power_management_configuration);
    if (configuration_result != ESP_OK) {
        ESP_LOGW(LOG_SOURCE, "La configuracion esp_pm devolvio 0x%02X (verifica CONFIG_PM_ENABLE)",
                 configuration_result);
    }
}

static void update_battery_level(void) {
    int raw_sum = 0;
    int valid_samples = 0;

    for (int i = 0; i < POWER_SAMPLE_COUNT; i++) {
        int raw = 0;
        if (adc_oneshot_read(shared_analog_converter_handle, BATTERY_ANALOG_CHANNEL, &raw) == ESP_OK) {
            raw_sum += raw;
            valid_samples++;
        }
    }

    if (valid_samples == 0) {
        return;
    }

    float average_raw_reading = (float)raw_sum / (float)valid_samples;
    float pin_voltage = (average_raw_reading / ANALOG_MAXIMUM_VALUE) * REFERENCE_VOLTAGE;
    float pack_voltage = pin_voltage * BATTERY_DIVIDER_RATIO;

    if (pack_voltage < 1.2f) {
        latest_battery_voltage = 0.0f;
        latest_battery_percentage = 0;
        return;
    }

    latest_battery_voltage = roundf(pack_voltage * 100.0f) / 100.0f;

    float battery_charge_percentage =
        ((pack_voltage - BATTERY_MIN_VOLTAGE) / (BATTERY_MAX_VOLTAGE - BATTERY_MIN_VOLTAGE)) * 100.0f;
    if (battery_charge_percentage < 0.0f)
        battery_charge_percentage = 0.0f;
    if (battery_charge_percentage > 100.0f)
        battery_charge_percentage = 100.0f;
    latest_battery_percentage = (uint8_t)lroundf(battery_charge_percentage);
}

void power_monitor_initialize(void) {
    adc_oneshot_chan_cfg_t channel_configuration = {.bitwidth = ADC_BITWIDTH_12, .atten = ADC_ATTEN_DB_12};

    ESP_ERROR_CHECK(adc_oneshot_config_channel(shared_analog_converter_handle, POWER_ANALOG_CHANNEL,
                                               &channel_configuration));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(shared_analog_converter_handle, BATTERY_ANALOG_CHANNEL,
                                               &channel_configuration));

    bool initial_transition = false;
    power_monitor_update(&initial_transition);
    if (!power_management_initialized) {
        apply_power_management_profile(current_power_source);
        power_management_initialized = true;
    }

    ESP_LOGI(LOG_SOURCE, "SAI iniciado. Fuente: %s | Bateria: %.2f V (%u%%)",
             power_monitor_get_source_string(), latest_battery_voltage, latest_battery_percentage);
}

void power_monitor_set_software_battery_mode(bool enabled) {
    if (software_battery_override == enabled) {
        return;
    }
    software_battery_override = enabled;
    ESP_LOGW(LOG_SOURCE, "Modo bateria por software: %s", enabled ? "ACTIVADO" : "DESACTIVADO");

    bool dummy = false;
    power_monitor_update(&dummy);
}

power_source_t power_monitor_update(bool *transitioned_to_battery) {
    if (transitioned_to_battery != NULL) {
        *transitioned_to_battery = false;
    }

    update_battery_level();

    power_source_t detected_power_source = current_power_source;

    if (software_battery_override) {
        detected_power_source = POWER_SOURCE_BATTERY_BACKUP;
    } else {
        int raw_reading_sum = 0;
        int valid_sample_count = 0;

        for (int sample_index = 0; sample_index < POWER_SAMPLE_COUNT; sample_index++) {
            int raw_reading = 0;
            if (adc_oneshot_read(shared_analog_converter_handle, POWER_ANALOG_CHANNEL, &raw_reading) ==
                ESP_OK) {
                raw_reading_sum += raw_reading;
                valid_sample_count++;
            }
        }

        if (valid_sample_count > 0) {
            float average_raw = (float)raw_reading_sum / (float)valid_sample_count;
            float pin_voltage = (average_raw / ANALOG_MAXIMUM_VALUE) * REFERENCE_VOLTAGE;

            if (pin_voltage > POWER_MAINS_VOLTAGE_THRESHOLD) {
                detected_power_source = POWER_SOURCE_MAINS;
            } else if (pin_voltage < POWER_BATTERY_VOLTAGE_THRESHOLD) {
                detected_power_source = POWER_SOURCE_BATTERY_BACKUP;
            }
        }
    }

    if (detected_power_source != current_power_source || !power_management_initialized) {
        if (current_power_source == POWER_SOURCE_MAINS &&
            detected_power_source == POWER_SOURCE_BATTERY_BACKUP) {
            ESP_LOGW(LOG_SOURCE, "CORTE DE RED / MODO BATERIA ACTIVADO -> BATERIA_BACKUP");
            if (transitioned_to_battery != NULL) {
                *transitioned_to_battery = true;
            }
        } else if (current_power_source == POWER_SOURCE_BATTERY_BACKUP &&
                   detected_power_source == POWER_SOURCE_MAINS) {
            ESP_LOGI(LOG_SOURCE, "RED ELECTRICA RESTAURADA");
        }

        current_power_source = detected_power_source;
        apply_power_management_profile(current_power_source);
        power_management_initialized = true;
    }

    return current_power_source;
}

power_source_t power_monitor_get_source(void) {
    return current_power_source;
}

const char *power_monitor_get_source_string(void) {
    return (current_power_source == POWER_SOURCE_MAINS) ? "RED_ELECTRICA" : "BATERIA_BACKUP";
}

float power_monitor_get_battery_voltage(void) {
    return latest_battery_voltage;
}

uint8_t power_monitor_get_battery_percentage(void) {
    return latest_battery_percentage;
}
