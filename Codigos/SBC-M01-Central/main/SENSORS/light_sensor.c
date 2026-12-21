#include "light_sensor.h"
#include "configuration.h"
#include "esp_adc/adc_oneshot.h"
#include <math.h>
#include <stdint.h>

#define LIGHT_SENSOR_ANALOG_CHANNEL ADC_CHANNEL_6
#define LIGHT_SENSOR_DARK_RAW_THRESHOLD 25.0f
#define LIGHT_SENSOR_BRIGHT_RAW_THRESHOLD 1900.0f
#define LIGHT_SENSOR_RESPONSE_GAMMA 0.55f

static adc_oneshot_unit_handle_t analog_converter_handle = NULL;

esp_err_t light_sensor_initialize(void) {
    if (analog_converter_handle != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    if (shared_analog_converter_handle != NULL) {
        analog_converter_handle = shared_analog_converter_handle;
    } else {
        const adc_oneshot_unit_init_cfg_t initialization_configuration = {.unit_id = ADC_UNIT_1,
                                                                          .ulp_mode = ADC_ULP_MODE_DISABLE};

        esp_err_t result = adc_oneshot_new_unit(&initialization_configuration, &analog_converter_handle);
        if (result != ESP_OK) {
            analog_converter_handle = NULL;
            return result;
        }
    }

    const adc_oneshot_chan_cfg_t channel_configuration = {.atten = ADC_ATTEN_DB_12,
                                                          .bitwidth = ADC_BITWIDTH_12};

    esp_err_t result = adc_oneshot_config_channel(analog_converter_handle, LIGHT_SENSOR_ANALOG_CHANNEL,
                                                  &channel_configuration);

    if (result != ESP_OK) {
        if (analog_converter_handle != shared_analog_converter_handle) {
            adc_oneshot_del_unit(analog_converter_handle);
        }
        analog_converter_handle = NULL;
        return result;
    }

    return ESP_OK;
}

esp_err_t light_sensor_read_raw(uint16_t *raw_value) {
    if (raw_value == NULL)
        return ESP_ERR_INVALID_ARG;
    if (analog_converter_handle == NULL)
        return ESP_ERR_INVALID_STATE;

    int measured_value = 0;
    esp_err_t result =
        adc_oneshot_read(analog_converter_handle, LIGHT_SENSOR_ANALOG_CHANNEL, &measured_value);
    if (result != ESP_OK)
        return result;

    *raw_value = (uint16_t)measured_value;
    return ESP_OK;
}

esp_err_t light_sensor_read_average(uint16_t *average_value) {
    if (average_value == NULL)
        return ESP_ERR_INVALID_ARG;

    uint32_t total_sum = 0;
    for (uint8_t sample_index = 0; sample_index < LIGHT_SENSOR_SAMPLE_COUNT; sample_index++) {
        uint16_t single_reading = 0;
        esp_err_t result = light_sensor_read_raw(&single_reading);
        if (result != ESP_OK)
            return result;
        total_sum += single_reading;
    }

    *average_value = (uint16_t)(total_sum / LIGHT_SENSOR_SAMPLE_COUNT);
    return ESP_OK;
}

esp_err_t light_sensor_read_percentage(uint8_t *light_percentage) {
    if (light_percentage == NULL)
        return ESP_ERR_INVALID_ARG;

    uint16_t average_raw = 0;
    esp_err_t result = light_sensor_read_average(&average_raw);
    if (result != ESP_OK)
        return result;

    float raw = (float)average_raw;
    if (raw <= LIGHT_SENSOR_DARK_RAW_THRESHOLD) {
        *light_percentage = 0;
        return ESP_OK;
    }
    if (raw >= LIGHT_SENSOR_BRIGHT_RAW_THRESHOLD) {
        *light_percentage = 100;
        return ESP_OK;
    }

    float normalized = (raw - LIGHT_SENSOR_DARK_RAW_THRESHOLD) /
                       (LIGHT_SENSOR_BRIGHT_RAW_THRESHOLD - LIGHT_SENSOR_DARK_RAW_THRESHOLD);
    float calibrated = powf(normalized, LIGHT_SENSOR_RESPONSE_GAMMA) * 100.0f;

    if (calibrated > 100.0f)
        calibrated = 100.0f;
    *light_percentage = (uint8_t)lroundf(calibrated);
    return ESP_OK;
}
