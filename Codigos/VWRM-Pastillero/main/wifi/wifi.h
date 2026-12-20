#ifndef WIFI_H
#define WIFI_H

#include <stdbool.h>

void wifi_initialize(void);

void wifi_start_with_saved_configuration(void);

bool wifi_is_connected(void);

bool wifi_is_connected_to_main_network(void);

#endif
