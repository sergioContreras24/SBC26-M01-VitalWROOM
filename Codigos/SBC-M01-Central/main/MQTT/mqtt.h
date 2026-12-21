#ifndef MQTT_H
#define MQTT_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "OLED.h"

void mqtt_start_thingsboard(void);
void mqtt_update_sensor_telemetry(float temperature_celsius, float humidity_percentage,
                                  float carbon_dioxide_percentage,
                                  float volatile_organic_compounds_percentage);
void mqtt_update_analog_telemetry(uint8_t light_percentage, const char *power_source, float battery_voltage,
                                  uint8_t battery_percentage);
void mqtt_publish_telemetry_immediately(void);
void mqtt_notify_night_sleep_state(bool night_sleep_active);
bool mqtt_request_firmware_update(void);

bool mqtt_enqueue_satellite_telemetry(const char *node_id, const char *raw_json_values,
                                      int64_t timestamp_milliseconds);
size_t mqtt_get_offline_queue_count(void);

environmental_thresholds_t mqtt_get_thresholds(void);

#endif
