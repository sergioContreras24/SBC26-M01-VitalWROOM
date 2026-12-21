#ifndef CLOCK_H
#define CLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

void clock_configure_time_zone(void);

bool clock_get_local_time(struct tm *local_time);

void clock_format_current_time(char *buffer, size_t buffer_size);

#endif
