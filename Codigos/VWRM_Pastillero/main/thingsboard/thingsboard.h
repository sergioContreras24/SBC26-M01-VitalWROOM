#ifndef THINGSBOARD_H
#define THINGSBOARD_H

#include <stdbool.h>
#include <stdint.h>

void thingsboard_start(void);

void thingsboard_send_event(const char *event, uint8_t doses, uint8_t remaining_doses, bool alert);

void thingsboard_send_attributes(void);

void thingsboard_send_battery(void);

#endif
