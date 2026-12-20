#ifndef OTA_H
#define OTA_H

#include <stdbool.h>

#define FIRMWARE_VERSION "V2.0.2"

#define OTA_MAXIMUM_URL_LENGTH 384

void ota_initialize(void);

void ota_log_firmware_version(void);

bool ota_is_in_progress(void);

void ota_start_update(const char *url);

void ota_process_shared_attributes(const char *json_text);

#endif
