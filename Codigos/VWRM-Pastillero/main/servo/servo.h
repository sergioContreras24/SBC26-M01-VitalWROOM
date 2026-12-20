#ifndef SERVO_H
#define SERVO_H

#include <stdbool.h>

void servo_initialize(void);

void servo_dispense_section(void);

bool servo_is_busy(void);

#endif
