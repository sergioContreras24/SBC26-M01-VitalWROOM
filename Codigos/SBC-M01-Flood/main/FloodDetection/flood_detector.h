#ifndef FLOOD_DETECTOR_H
#define FLOOD_DETECTOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "driver/gpio.h"

#define WATER_SENSOR_PIN GPIO_NUM_27

extern int night_start_hour;
extern int night_end_hour;

void configure_water_sensor(void);
bool sample_and_record_water_state(void);
bool get_pending_water_state(bool *water_detected);
void confirm_pending_water_state(void);
bool is_night_time(void);
uint8_t get_battery_percentage(void);
void enter_flood_deep_sleep(void);

void get_formatted_current_time(char *buffer, size_t buffer_capacity);
void flood_detector_run(void);

#endif
