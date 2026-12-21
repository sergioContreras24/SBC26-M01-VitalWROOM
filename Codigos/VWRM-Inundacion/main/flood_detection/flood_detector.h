#ifndef FLOOD_DETECTOR_H
#define FLOOD_DETECTOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void flood_detector_start(void);

bool flood_detector_sample_water_state(void);

bool flood_detector_get_pending_state(bool *water_detected);

void flood_detector_confirm_pending_state(void);

uint8_t flood_detector_get_battery_percentage(void);

void flood_detector_get_formatted_time(char *buffer, size_t buffer_size);

void flood_detector_enter_deep_sleep(void);

#endif
