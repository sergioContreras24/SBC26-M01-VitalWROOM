#pragma once

#include <stdint.h>

void start_thingsboard(void);
void publish_battery_telemetry(uint16_t millivolts, uint8_t calculated_percentage);
