#pragma once

#include <stdbool.h>

void fall_detector_start(void);
bool fall_sensor_is_operational(void);
void restart_after_firmware_update(void);
