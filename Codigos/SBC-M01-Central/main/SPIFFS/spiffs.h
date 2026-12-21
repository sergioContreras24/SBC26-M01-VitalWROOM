#ifndef SPIFFS_H
#define SPIFFS_H

#include <stdbool.h>
#include <stddef.h>

#define CONFIGURATION_FILE_PATH "/spiffs/config.txt"
#define SATELLITE_QUEUE_FILE_PATH "/spiffs/sat_queue.txt"
#define SATELLITE_KEY_FILE_PATH "/spiffs/satkey.txt"
#define WEB_APP_FILE_PATH "/spiffs/web.html"
#define MAXIMUM_WEB_APPLICATION_BYTES (40 * 1024)
#define SATELLITE_KEY_LENGTH 16

#define MAXIMUM_NETWORK_NAME_LENGTH 33
#define MAXIMUM_PASSWORD_LENGTH 65
#define MAXIMUM_TOKEN_LENGTH 40
#define MAXIMUM_PIN_LENGTH 16
#define MAXIMUM_SATELLITE_NODES 5

typedef struct {
    char node_id[20];
    bool pending;
    char ssid[MAXIMUM_NETWORK_NAME_LENGTH];
    char password[MAXIMUM_PASSWORD_LENGTH];
    char token[MAXIMUM_TOKEN_LENGTH];
} satellite_credentials_entry_t;

void create_configuration_file(void);

bool read_stored_configuration(char *network_name, char *network_password, char *device_token,
                               char *security_pin);

bool write_stored_configuration(const char *network_name, const char *network_password,
                                const char *device_token, const char *security_pin);

bool read_access_point_configuration(char *access_point_network_name, char *access_point_password);
bool write_access_point_configuration(const char *access_point_network_name,
                                      const char *access_point_password);

bool update_stored_security_pin(const char *new_security_pin);

bool normalize_node_identifier(const char *raw_identifier, char *normalized_out, size_t buffer_capacity);
bool queue_satellite_credentials(const char *raw_node_id, const char *ssid, const char *password,
                                 const char *token);
bool read_satellite_credentials(const char *raw_node_id, satellite_credentials_entry_t *entry_out,
                                bool mark_as_delivered);
void read_all_satellite_entries(satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES]);

bool read_satellite_key(char *key_out, size_t buffer_capacity);
bool regenerate_satellite_key(char *key_out, size_t buffer_capacity);

#endif
