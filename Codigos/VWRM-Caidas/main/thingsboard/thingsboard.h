#pragma once

#include <stdint.h>

void thingsboard_start(void);
void thingsboard_publish_battery(uint16_t millivolts, uint8_t calculated_percentage);
