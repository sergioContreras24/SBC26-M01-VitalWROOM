#ifndef WIFI_HEADER_H
#define WIFI_HEADER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FALLBACK_ACCESS_POINT_NAME "VWRM_Central_AP"
#define FALLBACK_ACCESS_POINT_PASSWORD "VWRM123456"
#define FALLBACK_ACCESS_POINT_CHANNEL 1
#define FALLBACK_ACCESS_POINT_MAXIMUM_CONNECTIONS 4

void wifi_initialize(void);
void wifi_configure_station(void);
void wifi_start(void);
void wifi_set_station_credentials(const char *network_name, const char *network_password);
void wifi_start_with_saved_configuration(void);
void wifi_register_event_handler(void);
bool wifi_is_connected(void);
bool wifi_is_access_point_active(void);
bool wifi_get_connection_info(char *network_name_output, size_t buffer_capacity,
                              int8_t *signal_strength_output);

#endif
