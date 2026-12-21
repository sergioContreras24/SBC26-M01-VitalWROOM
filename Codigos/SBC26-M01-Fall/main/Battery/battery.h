#ifndef BATTERY_READER_H
#define BATTERY_READER_H

#include <stdbool.h>
#include <stdint.h>

void configure_battery(void);

bool read_battery_level(uint16_t *millivolts, uint8_t *calculated_percentage);

#endif
