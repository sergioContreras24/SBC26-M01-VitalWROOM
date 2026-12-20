#ifndef MAILBOX_H
#define MAILBOX_H

#include <stdbool.h>
#include <stddef.h>


typedef enum {
    MAILBOX_NO_CHANGES,
    MAILBOX_APPLIED,
    MAILBOX_CENTRAL_NOT_FOUND,
    MAILBOX_NO_NODE_KEY,
    MAILBOX_ERROR,
} mailbox_result_t;

typedef bool (*mailbox_store_credentials_callback_t)(const char *ssid, const char *password, const char *token);

void mailbox_initialize(void);

bool mailbox_is_pin_correct(const char *pin);
bool mailbox_set_pin(const char *new_pin);

bool mailbox_set_node_key(const char *node_key);
bool mailbox_has_node_key(void);

bool mailbox_set_backup_access_point(const char *ssid, const char *password);

bool mailbox_get_backup_access_point(char *ssid, size_t ssid_size, char *password, size_t password_size);

mailbox_result_t mailbox_synchronize(const char *node_identifier, mailbox_store_credentials_callback_t store_credentials);

const char *mailbox_result_to_text(mailbox_result_t result);

#endif
