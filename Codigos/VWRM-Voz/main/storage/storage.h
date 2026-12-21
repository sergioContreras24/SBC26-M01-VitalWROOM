#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>

#define SSID_BUFFER_SIZE 33
#define PASSWORD_BUFFER_SIZE 65
#define TOKEN_BUFFER_SIZE 36

void storage_initialize(void);

bool storage_read_credentials(char *ssid, char *password, char *token);

bool storage_write_credentials(const char *ssid, const char *password, const char *token);

#endif
