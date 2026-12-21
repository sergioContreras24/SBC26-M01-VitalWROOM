#ifndef BATTERY_READER_H
#define BATTERY_READER_H

#include <stdbool.h>
#include <stdint.h>

void battery_initialize(void);

bool battery_read_level(uint16_t *millivolts, uint8_t *calculated_percentage);

#endif
