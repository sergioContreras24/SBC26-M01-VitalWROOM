#ifndef LIGHT_SENSOR_H
#define LIGHT_SENSOR_H

#include <stdint.h>
#include "esp_err.h"

esp_err_t light_sensor_initialize(void);
esp_err_t light_sensor_read_raw(uint16_t *raw_value);
esp_err_t light_sensor_read_average(uint16_t *average_value);
esp_err_t light_sensor_read_percentage(uint8_t *light_percentage);

#endif
