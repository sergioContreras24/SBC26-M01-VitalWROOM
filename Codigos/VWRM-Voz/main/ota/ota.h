#ifndef OTA_H
#define OTA_H

#include <stdbool.h>

#define FIRMWARE_VERSION "V1.0.1"

#define MAXIMUM_FIRMWARE_ADDRESS_LENGTH 384

extern bool ota_in_progress;

void ota_confirm_running_firmware(void);

void ota_log_firmware_version(void);

void ota_start_update(const char *firmware_address);

void ota_process_shared_attributes(const char *json_data);

#endif
