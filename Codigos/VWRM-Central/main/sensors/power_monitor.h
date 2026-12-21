#ifndef POWER_MONITOR_H
#define POWER_MONITOR_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { POWER_SOURCE_MAINS = 0, POWER_SOURCE_BATTERY_BACKUP } power_source_t;

void power_monitor_initialize(void);
power_source_t power_monitor_update(bool *transitioned_to_battery);
power_source_t power_monitor_get_source(void);
const char *power_monitor_get_source_string(void);

float power_monitor_get_battery_voltage(void);
uint8_t power_monitor_get_battery_percentage(void);

void power_monitor_set_software_battery_mode(bool enabled);

#endif
