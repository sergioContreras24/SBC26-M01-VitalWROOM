#pragma once

#include <stdbool.h>

void ota_confirm_running_firmware(void);
const char *ota_get_firmware_version(void);
void ota_log_firmware_version(void);

bool ota_process_shared_attributes(const char *json_data);
