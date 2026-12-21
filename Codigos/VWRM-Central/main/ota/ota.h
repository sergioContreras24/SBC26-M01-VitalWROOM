#ifndef OTA_H
#define OTA_H

#include <stdbool.h>
#include "esp_err.h"

#define FIRMWARE_VERSION "V1.0.1"

extern bool ota_in_progress;

void ota_confirm_running_firmware(void);
void ota_start_update(const char *download_address);
void ota_process_shared_attributes(const char *json_payload);

#endif
