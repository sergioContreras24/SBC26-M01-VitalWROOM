#include <stdint.h>

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"

#include "battery.h"

#define BATTERY_ADC_CHANNEL ADC_CHANNEL_0
#define BATTERY_ADC_ATTENUATION ADC_ATTEN_DB_12
#define BATTERY_DIVIDER_FACTOR 2.97f
#define BATTERY_CELL_COUNT 4
#define DISCARDED_SAMPLES 3
#define AVERAGED_SAMPLES 16
#define ADC_FULL_SCALE_RAW 4095
#define ADC_FULL_SCALE_MILLIVOLTS 2500

static const char *TAG = "PUERTA";

typedef struct {
    int millivolts_per_cell;
    int percentage;
} discharge_point_t;

static const discharge_point_t nimh_discharge_curve[] = {
    {1400, 100}, {1300, 90}, {1250, 70}, {1200, 45}, {1160, 20}, {1100, 8}, {1000, 0},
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
    battery_reading_t reading = {BATTERY_STATUS_OK, -1, 0};
    adc_oneshot_unit_handle_t adc = NULL;

    adc_oneshot_unit_init_cfg_t unit_configuration = {
        .unit_id = ADC_UNIT_1,
    };

    if (adc_oneshot_new_unit(&unit_configuration, &adc) != ESP_OK) {
        ESP_LOGE(TAG, "Error al iniciar el conversor ADC para leer la bateria");
        reading.status = BATTERY_STATUS_ADC_UNIT_FAILED;

        return reading;
    }

    adc_oneshot_chan_cfg_t channel_configuration = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = BATTERY_ADC_ATTENUATION,
    };

    if (adc_oneshot_config_channel(adc, BATTERY_ADC_CHANNEL, &channel_configuration) != ESP_OK) {
        ESP_LOGE(TAG, "Error al configurar el canal ADC para leer la bateria");
        adc_oneshot_del_unit(adc);
        reading.status = BATTERY_STATUS_ADC_CHANNEL_FAILED;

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
    }

    delete_calibration(calibration);
    adc_oneshot_del_unit(adc);

    if (average_raw < 0) {
        reading.status = BATTERY_STATUS_NO_SAMPLES;

        return reading;
    }

    int battery_millivolts = (int)(reading.pin_millivolts * BATTERY_DIVIDER_FACTOR);

    ESP_LOGI(TAG, "Bateria: pin=%d mV, bateria=%d mV (%s)", reading.pin_millivolts, battery_millivolts,
             calibrated ? "calibrado" : "sin calibrar");

    reading.percentage = percentage_from_cell_voltage(battery_millivolts / BATTERY_CELL_COUNT);

    return reading;
}
