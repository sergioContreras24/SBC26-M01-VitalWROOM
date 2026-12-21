#ifndef WIFI_H
#define WIFI_H

#include "esp_wifi.h"
void wifi_init(void);
void wifi_start_with_saved_configuration(void);
void wifi_register_event_handler(void);

#endif
