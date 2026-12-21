#ifndef CONFIGURATION_H
#define CONFIGURATION_H

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "driver/i2c.h"
#include "esp_adc/adc_oneshot.h"

#define I2C_MASTER_PORT I2C_NUM_0
#define I2C_MASTER_DATA_PIN 21
#define I2C_MASTER_CLOCK_PIN 22
#define I2C_MASTER_FREQUENCY_HERTZ 100000

#define DISPLAY_I2C_ADDRESS 0x3C
#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 64
#define DISPLAY_DARK_THRESHOLD_PERCENTAGE 10
#define DISPLAY_DARK_DIM_MILLISECONDS 30000
#define DISPLAY_DARK_TIMEOUT_MILLISECONDS 600000

#define HYGROMETER_I2C_ADDRESS 0x40
#define HYGROMETER_TEMPERATURE_REGISTER 0x00

#define AIR_QUALITY_I2C_ADDRESS 0x5A
#define AIR_QUALITY_STATUS_OK 0x00
#define AIR_QUALITY_STATUS_BUSY 0x01
#define AIR_QUALITY_STATUS_WARMING_UP 0x10

#define LIGHT_SENSOR_SAMPLE_COUNT 5

#define POWER_ANALOG_CHANNEL ADC_CHANNEL_7
#define BATTERY_ANALOG_CHANNEL ADC_CHANNEL_4
#define POWER_MAINS_VOLTAGE_THRESHOLD 2.0f
#define POWER_BATTERY_VOLTAGE_THRESHOLD 1.0f

extern SemaphoreHandle_t i2c_bus_mutex;
extern adc_oneshot_unit_handle_t shared_analog_converter_handle;

void configuration_initialize(void);

#endif
