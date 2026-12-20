#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stdint.h>

#define SSID_BUFFER_SIZE 33
#define PASSWORD_BUFFER_SIZE 65
#define TOKEN_BUFFER_SIZE 36
#define SCHEDULE_TEXT_BUFFER_SIZE 64
#define DOSES_TEXT_BUFFER_SIZE 32

void storage_initialize(void);

bool storage_read_credentials(char *ssid, char *password, char *token);

bool storage_write_credentials(const char *ssid, const char *password, const char *token);

bool storage_read_dispenser_state(char *schedule, char *doses, uint8_t *remaining_doses);
bool storage_write_dispenser_state(const char *schedule, const char *doses, uint8_t remaining_doses);

bool storage_write_pending_intake(uint8_t doses);
bool storage_read_pending_intake(uint8_t *doses);
void storage_clear_pending_intake(void);

#endif
