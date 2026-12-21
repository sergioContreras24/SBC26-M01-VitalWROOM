#ifndef POWER_MANAGEMENT_H
#define POWER_MANAGEMENT_H

#include <stdbool.h>

void configure_power_management(void);

void enable_wireless_power_saving(void);

void prevent_sleep(bool prevent);

#endif
