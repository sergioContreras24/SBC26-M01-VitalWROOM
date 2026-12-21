#ifndef SPIFFS_H
#define SPIFFS_H

#include <stdbool.h>

#define CONFIGURATION_FILE "/spiffs/config.txt"

#define MAXIMUM_NETWORK_NAME_LENGTH 33
#define MAXIMUM_PASSWORD_LENGTH 65
#define MAXIMUM_TOKEN_LENGTH 36

void create_configuration_file(void);
bool read_stored_configuration(char *ssid, char *password, char *token);
bool write_stored_configuration(const char *ssid, const char *password, const char *token);
bool read_wireless_configuration(char *ssid, char *password);

#endif
