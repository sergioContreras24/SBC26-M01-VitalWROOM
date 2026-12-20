#include <stdbool.h>
#include <stdint.h>

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "battery.h"

#include "servo.h"

#define BATTERY_ADC_CHANNEL ((adc_channel_t)CONFIG_BATTERY_ADC_GPIO)
#define BATTERY_ADC_ATTENUATION ADC_ATTEN_DB_12
#define DISCARDED_SAMPLES 3
#define AVERAGED_SAMPLES 16
#define SERVO_WAIT_STEP_MS 100
#define SERVO_WAIT_MAXIMUM_MS 5000
#define VOLTAGE_RECOVERY_DELAY_MS 300
#define ADC_FULL_SCALE_RAW 4095
#define ADC_FULL_SCALE_MILLIVOLTS 2500
#define ADC_SATURATION_MILLIVOLTS 2450

static const char *TAG = "BATERIA";

typedef struct {
    int millivolts_per_cell;
    int percentage;
} discharge_point_t;

static const discharge_point_t nimh_discharge_curve[] = {
    {1400, 100}, {1300, 90}, {1250, 70}, {1200, 45}, {1150, 20}, {1100, 8}, {1000, 0},
};

static uint8_t percentage_from_cell_voltage(int cell_millivolts)
{
    const int point_count = sizeof(nimh_discharge_curve) / sizeof(nimh_discharge_curve[0]);

    if (cell_millivolts >= nimh_discharge_curve[0].millivolts_per_cell) {
        return 100;
    }

    if (cell_millivolts <= nimh_discharge_curve[point_count - 1].millivolts_per_cell) {
        return 0;
    }

    for (int index = 0; index < point_count - 1; index++) {
        int high_millivolts = nimh_discharge_curve[index].millivolts_per_cell;
        int low_millivolts = nimh_discharge_curve[index + 1].millivolts_per_cell;

        if (cell_millivolts <= high_millivolts && cell_millivolts > low_millivolts) {
            int high_percentage = nimh_discharge_curve[index].percentage;
            int low_percentage = nimh_discharge_curve[index + 1].percentage;

            return (uint8_t)(low_percentage + ((cell_millivolts - low_millivolts) * (high_percentage - low_percentage)) /
                                                  (high_millivolts - low_millivolts));
        }
    }

    return 0;
}

static void wait_for_servo(void)
{
    bool servo_was_busy = false;

    for (int waited_ms = 0; servo_is_busy() && waited_ms < SERVO_WAIT_MAXIMUM_MS; waited_ms += SERVO_WAIT_STEP_MS) {
        servo_was_busy = true;
        vTaskDelay(pdMS_TO_TICKS(SERVO_WAIT_STEP_MS));
    }

    if (servo_was_busy) {
        vTaskDelay(pdMS_TO_TICKS(VOLTAGE_RECOVERY_DELAY_MS));
    }
}

static adc_cali_handle_t create_calibration(void)
{
    adc_cali_handle_t calibration = NULL;

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t configuration = {
        .unit_id = ADC_UNIT_1,
        .chan = BATTERY_ADC_CHANNEL,
        .atten = BATTERY_ADC_ATTENUATION,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    if (adc_cali_create_scheme_curve_fitting(&configuration, &calibration) != ESP_OK) {
        calibration = NULL;
    }
#endif

    return calibration;
}

static void delete_calibration(adc_cali_handle_t calibration)
{
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    if (calibration != NULL) {
        adc_cali_delete_scheme_curve_fitting(calibration);
    }
#endif
}

static int read_averaged_raw(adc_oneshot_unit_handle_t adc)
{
    int discarded = 0;

    for (int index = 0; index < DISCARDED_SAMPLES; index++) {
        adc_oneshot_read(adc, BATTERY_ADC_CHANNEL, &discarded);
    }

    int sum = 0;
    int valid_samples = 0;

    for (int index = 0; index < AVERAGED_SAMPLES; index++) {
        int raw = 0;

        if (adc_oneshot_read(adc, BATTERY_ADC_CHANNEL, &raw) == ESP_OK) {
            sum += raw;
            valid_samples++;
        }
    }

    return (valid_samples > 0) ? sum / valid_samples : -1;
}

battery_reading_t battery_read(void)
{
    battery_reading_t reading = {false, 0, 0, 0};
    adc_oneshot_unit_handle_t adc = NULL;

    wait_for_servo();

    adc_oneshot_unit_init_cfg_t unit_configuration = {
        .unit_id = ADC_UNIT_1,
    };

    if (adc_oneshot_new_unit(&unit_configuration, &adc) != ESP_OK) {
        ESP_LOGE(TAG, "No se ha podido iniciar el ADC");

        return reading;
    }

    adc_oneshot_chan_cfg_t channel_configuration = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = BATTERY_ADC_ATTENUATION,
    };

    if (adc_oneshot_config_channel(adc, BATTERY_ADC_CHANNEL, &channel_configuration) != ESP_OK) {
        ESP_LOGE(TAG, "No se ha podido configurar el canal ADC (GPIO %d)", CONFIG_BATTERY_ADC_GPIO);
        adc_oneshot_del_unit(adc);

        return reading;
    }

    adc_cali_handle_t calibration = create_calibration();
    const bool calibrated = (calibration != NULL);
    int average_raw = read_averaged_raw(adc);

    if (average_raw >= 0) {
        if (calibrated) {
            adc_cali_raw_to_voltage(calibration, average_raw, &reading.pin_millivolts);
        } else {
            reading.pin_millivolts = (average_raw * ADC_FULL_SCALE_MILLIVOLTS) / ADC_FULL_SCALE_RAW;
        }

        reading.valid = true;
    }

    delete_calibration(calibration);
    adc_oneshot_del_unit(adc);

    if (!reading.valid) {
        return reading;
    }

    if (reading.pin_millivolts >= ADC_SATURATION_MILLIVOLTS) {
        ESP_LOGW(TAG, "El ADC esta saturado (%d mV en el pin): la bateria real es igual o mayor que la medida",
                 reading.pin_millivolts);
    }

    reading.battery_millivolts = (reading.pin_millivolts * CONFIG_BATTERY_DIVIDER_FACTOR_X100) / 100;
    reading.percentage = percentage_from_cell_voltage(reading.battery_millivolts / CONFIG_BATTERY_CELL_COUNT);

    ESP_LOGI(TAG, "Bateria: pin=%d mV, total=%d mV (%d pilas) -> %u %% (%s)", reading.pin_millivolts, reading.battery_millivolts,
             CONFIG_BATTERY_CELL_COUNT, reading.percentage, calibrated ? "calibrado" : "sin calibrar");

    return reading;
}
