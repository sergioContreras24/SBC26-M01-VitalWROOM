#include "configuration.h"
#include "flood_detector.h"
#include "OTA.h"

void app_main(void) {
    check_firmware_rollback();
    apply_firmware_version_features();

    configuration_init();
    flood_detector_run();
}
