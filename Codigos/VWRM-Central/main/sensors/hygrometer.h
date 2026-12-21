#ifndef HYGROMETER_H
#define HYGROMETER_H

#include "esp_err.h"

esp_err_t hygrometer_initialize(void);
esp_err_t hygrometer_read_data(float *temperature_celsius, float *humidity_percentage);

#endif
