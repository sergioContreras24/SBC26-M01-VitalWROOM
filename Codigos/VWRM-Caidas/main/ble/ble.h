#ifndef BLE_H
#define BLE_H

#include <stdbool.h>

void ble_server_start(void);
void ble_server_stop(void);

bool ble_is_phone_connected(void);

#endif
