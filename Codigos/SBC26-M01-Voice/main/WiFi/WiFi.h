#ifndef WIFI_H
#define WIFI_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "esp_wifi.h"

void wifi_init(void);

void wifi_configure_station_interface(void);

void wifi_start(void);

void wifi_start_with_saved_configuration(void);

void wifi_set_station_interface_credentials(const char *SSID, const char *password);

void wifi_register_event_handler(void);

bool wifi_get_connection_info(char *network_name_output, size_t buffer_capacity,
                              int8_t *signal_strength_output);

#endif
