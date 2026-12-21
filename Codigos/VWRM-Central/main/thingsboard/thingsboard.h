#ifndef THINGSBOARD_H
#define THINGSBOARD_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "oled.h"

void thingsboard_start(void);
void thingsboard_update_sensor_telemetry(float temperature_celsius, float humidity_percentage, float carbon_dioxide_percentage,
                                         float volatile_organic_compounds_percentage);
void thingsboard_update_analog_telemetry(uint8_t light_percentage, const char *power_source, float battery_voltage,
                                         uint8_t battery_percentage);
void thingsboard_publish_telemetry_immediately(void);
void thingsboard_notify_night_sleep_state(bool night_sleep_active);
bool thingsboard_request_firmware_update(void);

bool thingsboard_enqueue_satellite_telemetry(const char *node_id, const char *raw_json_values, int64_t timestamp_milliseconds);
size_t thingsboard_get_offline_queue_count(void);

environmental_thresholds_t thingsboard_get_thresholds(void);

#endif
