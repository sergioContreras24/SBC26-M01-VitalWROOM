#ifndef NIGHT_SCHEDULE_H
#define NIGHT_SCHEDULE_H

#include <stddef.h>
#include <stdbool.h>

#define NIGHT_TIME_UNCHANGED (-1)
#define NIGHT_TIME_TEXT_SIZE 6

typedef struct {
    int start_minute;
    int end_minute;
} night_schedule_t;

int night_schedule_parse_time(const char *text);

void night_schedule_format_time(int minutes, char *text, size_t text_size);

night_schedule_t night_schedule_apply(int start_minute, int end_minute);

void night_schedule_set_night_only(bool night_only);

bool night_schedule_is_night_only(void);

#define NO_DAYTIME_SLEEP (-1)

int night_schedule_seconds_until_night(void);

bool night_schedule_is_night_time(void);

#endif
