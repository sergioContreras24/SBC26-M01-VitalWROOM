#include <stdbool.h>
#include <stdint.h>
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sdkconfig.h"
#include "battery.h"
#include "MQTT.h"

#if CONFIG_BATERIA_HABILITADA

#define BATTERY_READER_CHANNEL ((adc_channel_t)CONFIG_BATERIA_GPIO)
#define BATTERY_READER_ATTENUATION ADC_ATTEN_DB_12
#define BATTERY_READING_COUNT 16
#define BATTERY_READER_DIVIDER_RATIO 2
#define FLOATING_PIN_THRESHOLD_MILLIVOLTS 150
#define FIRST_BATTERY_READING_DELAY_MICROSECONDS (20 * 1000 * 1000)

static const char *LOG_SOURCE = "BATERIA";

static adc_oneshot_unit_handle_t analog_converter = NULL;
static adc_cali_handle_t calibration = NULL;
static esp_timer_handle_t timer_handle = NULL;
static esp_timer_handle_t initial_reading_timer = NULL;

bool read_battery_level(uint16_t *millivolts, uint8_t *calculated_percentage) {
    int sum = 0;
    int samples = 0;
    int raw_measurement;
    int measured_pin_millivolts = 0;

    if (analog_converter == NULL) {

        return false;
    }

    for (int i = 0; i < BATTERY_READING_COUNT; i++) {
        if (adc_oneshot_read(analog_converter, BATTERY_READER_CHANNEL, &raw_measurement) == ESP_OK) {
            sum += raw_measurement;
            samples++;
        }
    }

    if (samples == 0) {

        return false;
    }

    raw_measurement = sum / samples;

    if (calibration == NULL ||
        adc_cali_raw_to_voltage(calibration, raw_measurement, &measured_pin_millivolts) != ESP_OK) {

        measured_pin_millivolts = (raw_measurement * 3100) / 4095;
    }

    if (measured_pin_millivolts < FLOATING_PIN_THRESHOLD_MILLIVOLTS) {

        return false;
    }

    int measured_battery_millivolts = measured_pin_millivolts * BATTERY_READER_DIVIDER_RATIO;
    int measurement_range = CONFIG_BATERIA_MV_MAX - CONFIG_BATERIA_MV_MIN;
    int computed_percentage =
        ((measured_battery_millivolts - CONFIG_BATERIA_MV_MIN) * 100) / measurement_range;

    if (computed_percentage < 0) {
        computed_percentage = 0;
    }
    if (computed_percentage > 100) {
        computed_percentage = 100;
    }

    *millivolts = (uint16_t)measured_battery_millivolts;
    *calculated_percentage = (uint8_t)computed_percentage;

    return true;
}

static void battery_reading_timer_callback(void *callback_argument) {
    uint16_t millivolts;
    uint8_t calculated_percentage;

    if (read_battery_level(&millivolts, &calculated_percentage)) {
        ESP_LOGI(LOG_SOURCE, "Bateria: %u mV (%u %%)", millivolts, calculated_percentage);
        publish_battery_telemetry(millivolts, calculated_percentage);
    } else {
        ESP_LOGI(LOG_SOURCE, "Sin bateria conectada (alimentacion por USB)");
    }
}

static void first_battery_reading_callback(void *callback_argument) {
    battery_reading_timer_callback(NULL);
    esp_timer_start_periodic(timer_handle, (uint64_t)CONFIG_BATERIA_PERIODO_MIN * 60 * 1000 * 1000);
}

void configure_battery(void) {
    ESP_LOGI(LOG_SOURCE, "Configurando medida de bateria (GPIO %d, ADC1)...", CONFIG_BATERIA_GPIO);

    adc_oneshot_unit_init_cfg_t unit_settings = {.unit_id = ADC_UNIT_1};
    adc_oneshot_chan_cfg_t channel_settings = {.bitwidth = ADC_BITWIDTH_DEFAULT,
                                               .atten = BATTERY_READER_ATTENUATION};

    if (adc_oneshot_new_unit(&unit_settings, &analog_converter) != ESP_OK ||
        adc_oneshot_config_channel(analog_converter, BATTERY_READER_CHANNEL, &channel_settings) != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "No se ha podido configurar el ADC");
        analog_converter = NULL;

        return;
    }

    adc_cali_curve_fitting_config_t calibration_settings = {
        .unit_id = ADC_UNIT_1,
        .chan = BATTERY_READER_CHANNEL,
        .atten = BATTERY_READER_ATTENUATION,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    if (adc_cali_create_scheme_curve_fitting(&calibration_settings, &calibration) != ESP_OK) {
        ESP_LOGW(LOG_SOURCE, "ADC sin calibrar, la lectura sera aproximada");
        calibration = NULL;
    }

    const esp_timer_create_args_t periodic_timer = {.callback = battery_reading_timer_callback,
                                                    .name = "bateria"};
    const esp_timer_create_args_t initial_value = {.callback = first_battery_reading_callback,
                                                   .name = "bateria_inicial"};

    if (esp_timer_create(&periodic_timer, &timer_handle) == ESP_OK &&
        esp_timer_create(&initial_value, &initial_reading_timer) == ESP_OK) {

        esp_timer_start_once(initial_reading_timer, FIRST_BATTERY_READING_DELAY_MICROSECONDS);
    }
}

#else

void configure_battery(void) {
}

bool read_battery_level(uint16_t *millivolts, uint8_t *calculated_percentage) {
    return false;
}

#endif
