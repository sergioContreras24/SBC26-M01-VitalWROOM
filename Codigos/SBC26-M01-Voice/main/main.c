#include "configuration.h"
#include "WiFi.h"
#include "OTA.h"
#include "voice.h"

void app_main(void) {
    apply_firmware_version_features();
    configuration_persistent_storage();
    configuration_flash_storage();
    configuration_network();
    configuration_events();
    configuration_network_interface();
    configuration_wifi();
    configuration_power_management();
    configuration_bluetooth();
    configuration_ota();
    initialize_voice_node();
    wifi_start_with_saved_configuration();
}
