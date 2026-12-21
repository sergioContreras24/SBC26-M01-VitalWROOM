#ifndef OTA_H
#define OTA_H

#include <stdbool.h>

#define FIRMWARE_VERSION "V1.0.7"

void ota_confirm_running_firmware(void);

void ota_log_firmware_version(void);

bool ota_is_in_progress(void);

void ota_process_shared_attributes(const char *json_text);

#endif
