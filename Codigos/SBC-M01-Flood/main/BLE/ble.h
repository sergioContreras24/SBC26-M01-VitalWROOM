#ifndef BLE_H
#define BLE_H

#include <stdbool.h>
#include <stdatomic.h>

extern atomic_bool bluetooth_client_connected;

void bluetooth_server_start(void);
void bluetooth_server_deinitialize(void);

#endif
