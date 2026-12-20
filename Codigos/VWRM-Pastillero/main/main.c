#include <stdlib.h>
#include <time.h>

#include "initialization.h"
#include "ota.h"
#include "pill_dispenser.h"
#include "wifi.h"

#define LOCAL_TIME_ZONE "CET-1CEST,M3.5.0,M10.5.0"

void app_main(void)
{
    setenv("TZ", LOCAL_TIME_ZONE, 1);
    tzset();

    ota_log_firmware_version();
    system_initialize();
    pill_dispenser_start();
    wifi_start_with_saved_configuration();
}
