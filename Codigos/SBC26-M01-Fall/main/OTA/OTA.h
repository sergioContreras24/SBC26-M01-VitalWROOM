#pragma once

#include <stdbool.h>

void configure_ota(void);
const char *installed_firmware_version(void);
void apply_firmware_version_features(void);

bool process_firmware_shared_attributes(const char *json_data);
