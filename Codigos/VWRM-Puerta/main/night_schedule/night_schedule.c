#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#include "night_schedule.h"

#include "clock.h"

#define MINUTES_PER_HOUR 60
#define SECONDS_PER_MINUTE 60
#define MINUTES_PER_DAY (24 * MINUTES_PER_HOUR)
#define SECONDS_PER_DAY (MINUTES_PER_DAY * SECONDS_PER_MINUTE)
#define NIGHT_START_MARGIN_SECONDS 2
#define DEFAULT_START_MINUTE (22 * MINUTES_PER_HOUR)
#define DEFAULT_END_MINUTE (7 * MINUTES_PER_HOUR)

static const char *TAG = "PUERTA";

static RTC_DATA_ATTR int start_minute = DEFAULT_START_MINUTE;
static RTC_DATA_ATTR int end_minute = DEFAULT_END_MINUTE;

static RTC_DATA_ATTR bool night_only = false;

static portMUX_TYPE schedule_lock = portMUX_INITIALIZER_UNLOCKED;

static bool is_valid_minute(int minute)
{
    return minute >= 0 && minute < MINUTES_PER_DAY;
}

int night_schedule_parse_time(const char *text)
{
    if (text == NULL) {
        return NIGHT_TIME_UNCHANGED;
    }

    int hour;
    int minute = 0;
    int characters_read = 0;

    if (sscanf(text, "%d:%d%n", &hour, &minute, &characters_read) != 2) {
        characters_read = 0;

        if (sscanf(text, "%d%n", &hour, &characters_read) != 1) {
            return NIGHT_TIME_UNCHANGED;
        }
    }

    if (text[characters_read] != '\0') {
        return NIGHT_TIME_UNCHANGED;
    }

    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        return NIGHT_TIME_UNCHANGED;
    }

    return hour * MINUTES_PER_HOUR + minute;
}

void night_schedule_format_time(int minutes, char *text, size_t text_size)
{
    snprintf(text, text_size, "%02d:%02d", minutes / MINUTES_PER_HOUR, minutes % MINUTES_PER_HOUR);
}

night_schedule_t night_schedule_apply(int new_start_minute, int new_end_minute)
{
    portENTER_CRITICAL(&schedule_lock);

    if (is_valid_minute(new_start_minute)) {
        start_minute = new_start_minute;
    }

    if (is_valid_minute(new_end_minute)) {
        end_minute = new_end_minute;
    }

    night_schedule_t applied = {start_minute, end_minute};

    portEXIT_CRITICAL(&schedule_lock);

    return applied;
}

void night_schedule_set_night_only(bool new_night_only)
{
    portENTER_CRITICAL(&schedule_lock);
    night_only = new_night_only;
    portEXIT_CRITICAL(&schedule_lock);
}

bool night_schedule_is_night_only(void)
{
    portENTER_CRITICAL(&schedule_lock);
    bool current_night_only = night_only;
    portEXIT_CRITICAL(&schedule_lock);

    return current_night_only;
}

int night_schedule_seconds_until_night(void)
{
    struct tm local_time;

    if (!night_schedule_is_night_only() || !clock_get_local_time(&local_time) || night_schedule_is_night_time()) {
        return NO_DAYTIME_SLEEP;
    }

    portENTER_CRITICAL(&schedule_lock);
    int current_start_minute = start_minute;
    portEXIT_CRITICAL(&schedule_lock);

    int current_second = (local_time.tm_hour * MINUTES_PER_HOUR + local_time.tm_min) * SECONDS_PER_MINUTE + local_time.tm_sec;
    int seconds_left = (current_start_minute * SECONDS_PER_MINUTE - current_second + SECONDS_PER_DAY) % SECONDS_PER_DAY;

    return seconds_left + NIGHT_START_MARGIN_SECONDS;
}

bool night_schedule_is_night_time(void)
{
    struct tm local_time;

    if (!clock_get_local_time(&local_time)) {
        ESP_LOGW(TAG, "Reloj no sincronizado aun. Asumiendo modo alerta por seguridad.");

        return true;
    }

    portENTER_CRITICAL(&schedule_lock);
    int current_start_minute = start_minute;
    int current_end_minute = end_minute;
    portEXIT_CRITICAL(&schedule_lock);

    int current_minute = local_time.tm_hour * MINUTES_PER_HOUR + local_time.tm_min;

    if (current_start_minute > current_end_minute) {
        return current_minute >= current_start_minute || current_minute < current_end_minute;
    }

    return current_minute >= current_start_minute && current_minute < current_end_minute;
}
