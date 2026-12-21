#ifndef MQTT_H
#define MQTT_H

#include <stdbool.h>
#include <stdint.h>

void thingsboard_start(void);

void thingsboard_publish_voice(const char *voice_command, bool help_requested);

void thingsboard_publish_wifi_status(void);

void thingsboard_publish_attributes(void);

#endif
