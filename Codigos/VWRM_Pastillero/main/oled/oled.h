#ifndef OLED_H
#define OLED_H

#include <stdbool.h>
#include <stdint.h>

void oled_initialize(void);

void oled_show_status(const char *current_time, const char *next_intake, uint8_t remaining_doses, bool connected);

void oled_show_message(const char *line_1, const char *line_2, const char *line_3, const char *line_4);

#endif
