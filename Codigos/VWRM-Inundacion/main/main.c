#include "flood_detector.h"
#include "initialization.h"
#include "ota.h"

void app_main(void)
{
    ota_confirm_running_firmware();
    ota_log_firmware_version();

    system_initialize();
    flood_detector_start();
}
