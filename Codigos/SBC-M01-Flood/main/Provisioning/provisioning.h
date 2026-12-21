#ifndef PROVISIONING_H
#define PROVISIONING_H

#include <stdbool.h>

typedef enum {
    PROVISIONING_OK,
    PROVISIONING_INCORRECT_PIN,
    PROVISIONING_LOCKED,
    PROVISIONING_INVALID_FORMAT,
    PROVISIONING_STORAGE_ERROR,
} provisioning_result_t;

void provisioning_init(void);
provisioning_result_t provisioning_process_message(char *message_text, bool received_by_bluetooth);
const char *provisioning_result_text(provisioning_result_t operation_outcome);
void provisioning_restart_soon(void);
void provisioning_start_http(void);

#endif
