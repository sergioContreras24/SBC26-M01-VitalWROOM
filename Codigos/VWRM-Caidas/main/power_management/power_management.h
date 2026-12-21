#ifndef POWER_MANAGEMENT_H
#define POWER_MANAGEMENT_H

#include <stdbool.h>

void power_management_initialize(void);

void power_management_enable_wifi_saving(void);

void power_management_prevent_sleep(bool prevent);

#endif
