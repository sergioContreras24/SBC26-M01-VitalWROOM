#ifndef WIFI_H
#define WIFI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void wifi_initialize(void);

void wifi_start_with_saved_configuration(void);

bool wifi_get_connection_info(char *network_name_output, size_t buffer_capacity, int8_t *signal_strength_output);

#endif
