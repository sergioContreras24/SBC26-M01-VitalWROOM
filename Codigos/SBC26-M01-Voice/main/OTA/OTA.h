#ifndef FIRMWARE_UPDATE_H
#define FIRMWARE_UPDATE_H

#include <stdbool.h>

#define FIRMWARE_VERSION "V1.0.1"

#define MAXIMUM_FIRMWARE_ADDRESS_LENGTH 384

extern bool firmware_installation_in_progress;

void configure_ota(void);

void apply_firmware_version_features(void);

void perform_ota_update(const char *firmware_address);

void process_firmware_shared_attributes(const char *json_data);

#endif
