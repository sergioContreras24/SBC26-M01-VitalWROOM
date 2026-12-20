#ifndef BATTERY_H
#define BATTERY_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool valid;
    int pin_millivolts;
    int battery_millivolts;
    uint8_t percentage;
} battery_reading_t;

battery_reading_t battery_read(void);

#endif
