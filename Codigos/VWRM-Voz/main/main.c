#include "initialization.h"
#include "ota.h"
#include "voice.h"
#include "wifi.h"

void app_main(void)
{
    ota_confirm_running_firmware();
    ota_log_firmware_version();

    system_initialize();
    voice_start();
    wifi_start_with_saved_configuration();
}
