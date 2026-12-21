#include "fall_detector.h"
#include "initialization.h"
#include "ota.h"
#include "wifi.h"

void app_main(void)
{
    ota_confirm_running_firmware();
    ota_log_firmware_version();

    system_initialize();
    fall_detector_start();
    wifi_start_with_saved_configuration();
}
