#ifndef PILL_DISPENSER_H
#define PILL_DISPENSER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PILL_DISPENSER_MAXIMUM_INTAKES 8
#define PILL_DISPENSER_MAXIMUM_DOSES_PER_INTAKE 5

void pill_dispenser_initialize(void);

void pill_dispenser_start(void);

bool pill_dispenser_set_schedule(const char *schedule);
bool pill_dispenser_set_doses(const char *doses);

void pill_dispenser_get_configuration(char *schedule, size_t schedule_size, char *doses, size_t doses_size,
                                      uint8_t *remaining_doses);

bool pill_dispenser_request_dispense(uint8_t doses);
bool pill_dispenser_request_refill(uint8_t loaded_doses);
bool pill_dispenser_request_confirmation(void);
void pill_dispenser_confirm_from_isr(void);

bool pill_dispenser_is_idle(void);

#endif
