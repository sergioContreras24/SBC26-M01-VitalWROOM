#ifndef OLED_H
#define OLED_H

#include <stdbool.h>
#include <stdint.h>
#include "power_monitor.h"

typedef struct {
    float minimum_warning_temperature;
    float minimum_critical_temperature;
    float maximum_warning_temperature;
    float maximum_critical_temperature;

    float minimum_warning_humidity;
    float minimum_critical_humidity;
    float maximum_warning_humidity;
    float maximum_critical_humidity;

    float maximum_warning_carbon_dioxide_percentage;
    float maximum_critical_carbon_dioxide_percentage;

    float maximum_warning_organic_compounds_percentage;
    float maximum_critical_organic_compounds_percentage;
} environmental_thresholds_t;

void display_initialize(void);
void display_trigger_test_alert(uint32_t duration_milliseconds);
void display_trigger_satellite_alert(const char *node_id, const char *alert_text,
                                     uint32_t duration_milliseconds);
void display_silence_alarms(void);

const char *display_get_state_string(void);
bool display_is_night_sleep_active(void);

void display_update(float temperature_celsius, float humidity_percentage, float carbon_dioxide_percentage,
                    float volatile_organic_compounds_percentage, uint8_t light_percentage,
                    power_source_t power_source, bool wifi_connected, bool access_point_active,
                    const environmental_thresholds_t *thresholds);

#endif
