#ifndef FIRMWARE_UPDATE_H
#define FIRMWARE_UPDATE_H

#include "esp_err.h"
#include <stdbool.h>

#define FIRMWARE_VERSION "V3"

extern bool firmware_update_active;

void check_firmware_rollback(void);
void perform_ota_update(const char *download_url);
void process_firmware_shared_attributes(const char *json_data);
void apply_firmware_version_features(void);

#endif
