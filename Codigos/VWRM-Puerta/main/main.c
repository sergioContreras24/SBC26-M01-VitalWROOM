#include "initialization.h"
#include "door.h"
#include "ota.h"

void app_main(void)
{
    ota_confirm_running_firmware();
    ota_log_firmware_version();

    system_initialize();
    door_start();
}
