#ifndef FIRMWARE_UPDATE_HEADER_H
#define FIRMWARE_UPDATE_HEADER_H

#include <stdbool.h>
#include "esp_err.h"

#define FIRMWARE_VERSION "V1.0.1"

extern bool firmware_update_in_progress;

void firmware_update_check_rollback(void);
void firmware_update_trigger_asynchronous(const char *download_address);
void firmware_update_process_shared_attributes(const char *json_payload);

#endif
