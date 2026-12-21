#include "voice_update_status.h"
#include "oled.h"
#include "esp_log.h"

bool voice_can_install_firmware_update(void)
{
    return true;
}

void display_show_message(const char *heading, const char *first_message_line, const char *second_message_line,
                          const char *third_message_line)
{
    ESP_LOGI("VOZ", "%s %s %s %s", heading ? heading : "", first_message_line ? first_message_line : "",
             second_message_line ? second_message_line : "", third_message_line ? third_message_line : "");
}
