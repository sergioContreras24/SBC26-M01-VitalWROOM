#include "configuration.h"
#include "WiFi.h"
#include "fall_detector.h"
#include "OTA.h"

void app_main(void) {
    apply_firmware_version_features();
    configuration_init();
    start_fall_detector();
    configure_ota();
    wifi_start_with_saved_configuration();
}
