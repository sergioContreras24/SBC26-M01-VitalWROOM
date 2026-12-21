#ifndef BATTERY_H
#define BATTERY_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BATTERY_STATUS_OK = 0,
    BATTERY_STATUS_ADC_UNIT_FAILED = 1,
    BATTERY_STATUS_ADC_CHANNEL_FAILED = 2,
    BATTERY_STATUS_NO_SAMPLES = 3,
} battery_status_t;

typedef struct {
    battery_status_t status;
    int pin_millivolts;
    uint8_t percentage;
} battery_reading_t;

battery_reading_t battery_read(void);

#endif
