#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "clock.h"

#define MINIMUM_VALID_YEAR 2024
#define TIME_ZONE "CET-1CEST,M3.5.0,M10.5.0/3"

void clock_configure_time_zone(void)
{
    setenv("TZ", TIME_ZONE, 1);
    tzset();
}

bool clock_get_local_time(struct tm *local_time)
{
    time_t now;

    time(&now);
    localtime_r(&now, local_time);

    return local_time->tm_year >= (MINIMUM_VALID_YEAR - 1900);
}

void clock_format_current_time(char *buffer, size_t buffer_size)
{
    struct tm local_time;

    if (!clock_get_local_time(&local_time)) {
        snprintf(buffer, buffer_size, "SIN_HORA");

        return;
    }

    strftime(buffer, buffer_size, "%d/%m %H:%M:%S", &local_time);
}
