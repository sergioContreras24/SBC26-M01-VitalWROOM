#ifndef MQTT_H
#define MQTT_H

#include <stdbool.h>
#include <stdint.h>

void start_thingsboard(void);

void publish_voice_telemetry(const char *voice_command, bool help_requested);

void publish_wireless_status(void);

void publish_device_attributes(void);

#endif
