#ifndef WIFI_H
#define WIFI_H

#include <stdbool.h>
#include "esp_wifi.h"
bool wifi_store_backup_access_point(const char *ssid, const char *password);
void wifi_init(void);
void wifi_start_with_saved_configuration(void);
void wifi_register_event_handler(void);

#endif
