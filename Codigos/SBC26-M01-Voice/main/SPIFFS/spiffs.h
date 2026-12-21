#ifndef SPIFFS_H
#define SPIFFS_H

#include <stdbool.h>
#include <stdint.h>

#define CONFIGURATION_FILE "/spiffs/config.txt"
#define OLD_CONFIGURATION_FILE "/spiffs/configuracion_wifi.txt"

#define MAXIMUM_NETWORK_NAME_LENGTH 33
#define MAXIMUM_PASSWORD_LENGTH 65
#define MAXIMUM_TOKEN_LENGTH 65
#define MAXIMUM_PIN_LENGTH 17
#define MAXIMUM_SCHEDULE_TEXT_LENGTH 64
#define MAXIMUM_DOSE_TEXT_LENGTH 32

void create_configuration_file(void);

bool read_stored_configuration(char *SSID, char *password, char *token, char *pin);

bool write_stored_configuration(const char *SSID, const char *password, const char *token, const char *pin);

bool update_stored_security_pin(const char *replacement_pin);

bool update_stored_device_token(const char *replacement_token);

bool read_wireless_configuration(char *SSID, char *password);

#endif
