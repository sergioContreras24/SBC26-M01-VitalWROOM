#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "wifi.h"
#include "spiffs.h"

static const char *LOG_SOURCE = "ALMACENAMIENTO_SPIFFS";
static SemaphoreHandle_t storage_mutex = NULL;

static const char *KNOWN_SATELLITE_IDENTIFIERS[MAXIMUM_SATELLITE_NODES] = {
    "NODO_PUERTA", "NODO_PASTILLERO", "NODO_CAIDAS", "NODO_BANO", "NODO_VOZ"};

static void ensure_storage_mutex(void) {
    if (storage_mutex == NULL) {
        storage_mutex = xSemaphoreCreateMutex();
    }
}

static void write_default_configuration(void) {
    FILE *configuration_file = fopen(CONFIGURATION_FILE_PATH, "w");
    if (configuration_file == NULL) {
        ESP_LOGE(LOG_SOURCE, "No se pudo crear %s", CONFIGURATION_FILE_PATH);
        return;
    }

    fprintf(configuration_file, "SSID: %s\n", CONFIG_VWRM_DEFAULT_WIFI_SSID);
    fprintf(configuration_file, "PSWD: %s\n", CONFIG_VWRM_DEFAULT_WIFI_PASSWORD);
    fprintf(configuration_file, "TOKEN: %s\n", CONFIG_VWRM_DEFAULT_TB_TOKEN);
    fprintf(configuration_file, "PIN: %s\n", CONFIG_VWRM_DEFAULT_SECURITY_PIN);
    fprintf(configuration_file, "AP_SSID: %s\n", FALLBACK_ACCESS_POINT_NAME);
    fprintf(configuration_file, "AP_PSWD: %s\n", FALLBACK_ACCESS_POINT_PASSWORD);

    fclose(configuration_file);
    ESP_LOGI(LOG_SOURCE, "Configuracion inicial escrita en %s", CONFIGURATION_FILE_PATH);
}

static void
save_all_satellite_entries_locked(const satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES]) {
    FILE *file = fopen(SATELLITE_QUEUE_FILE_PATH, "w");
    if (file == NULL) {
        ESP_LOGE(LOG_SOURCE, "No se pudo escribir %s", SATELLITE_QUEUE_FILE_PATH);
        return;
    }

    for (int i = 0; i < MAXIMUM_SATELLITE_NODES; i++) {
        fprintf(file, "%s|%d|%s|%s|%s\n", entries[i].node_id, entries[i].pending ? 1 : 0, entries[i].ssid,
                entries[i].password, entries[i].token);
    }

    fclose(file);
}

static void
load_all_satellite_entries_locked(satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES]) {
    memset(entries, 0, sizeof(satellite_credentials_entry_t) * MAXIMUM_SATELLITE_NODES);
    for (int i = 0; i < MAXIMUM_SATELLITE_NODES; i++) {
        strncpy(entries[i].node_id, KNOWN_SATELLITE_IDENTIFIERS[i], sizeof(entries[i].node_id) - 1);
    }

    FILE *file = fopen(SATELLITE_QUEUE_FILE_PATH, "r");
    if (file == NULL) {
        save_all_satellite_entries_locked(entries);
        return;
    }

    char line[220];
    while (fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        char *first_separator = strchr(line, '|');
        if (!first_separator)
            continue;
        *first_separator = '\0';

        char *second_separator = strchr(first_separator + 1, '|');
        if (!second_separator)
            continue;
        *second_separator = '\0';

        char *third_separator = strchr(second_separator + 1, '|');
        if (!third_separator)
            continue;
        *third_separator = '\0';

        char *fourth_separator = strchr(third_separator + 1, '|');
        if (!fourth_separator)
            continue;
        *fourth_separator = '\0';

        for (int i = 0; i < MAXIMUM_SATELLITE_NODES; i++) {
            if (strcmp(line, entries[i].node_id) == 0) {
                entries[i].pending = (atoi(first_separator + 1) != 0);
                strncpy(entries[i].ssid, second_separator + 1, MAXIMUM_NETWORK_NAME_LENGTH - 1);
                strncpy(entries[i].password, third_separator + 1, MAXIMUM_PASSWORD_LENGTH - 1);
                strncpy(entries[i].token, fourth_separator + 1, MAXIMUM_TOKEN_LENGTH - 1);
                break;
            }
        }
    }

    fclose(file);
}

void create_configuration_file(void) {
    ensure_storage_mutex();

    FILE *configuration_file = fopen(CONFIGURATION_FILE_PATH, "r");
    if (configuration_file == NULL) {
        write_default_configuration();
    } else {
        int first_character = fgetc(configuration_file);
        fclose(configuration_file);

        if (first_character == EOF) {
            write_default_configuration();
        } else {
            char test_network_name[MAXIMUM_NETWORK_NAME_LENGTH],
                test_network_password[MAXIMUM_PASSWORD_LENGTH];
            char test_token[MAXIMUM_TOKEN_LENGTH], test_pin[MAXIMUM_PIN_LENGTH];
            if (!read_stored_configuration(test_network_name, test_network_password, test_token, test_pin)) {
                ESP_LOGW(LOG_SOURCE, "Archivo de configuracion danado. Regenerando...");
                write_default_configuration();
            }
        }
    }

    xSemaphoreTake(storage_mutex, portMAX_DELAY);
    satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES];
    load_all_satellite_entries_locked(entries);
    xSemaphoreGive(storage_mutex);
}

bool read_stored_configuration(char *network_name, char *network_password, char *device_token,
                               char *security_pin) {
    ensure_storage_mutex();
    xSemaphoreTake(storage_mutex, portMAX_DELAY);

    FILE *configuration_file = fopen(CONFIGURATION_FILE_PATH, "r");
    char line_buffer[160];

    bool network_name_found = false;
    bool network_password_found = false;
    bool device_token_found = false;
    bool security_pin_found = false;

    if (configuration_file == NULL) {
        xSemaphoreGive(storage_mutex);
        ESP_LOGE(LOG_SOURCE, "No se ha podido abrir %s", CONFIGURATION_FILE_PATH);
        return false;
    }

    while (fgets(line_buffer, sizeof(line_buffer), configuration_file) != NULL) {
        if (strncmp(line_buffer, "SSID:", 5) == 0) {
            char *numeric_value = line_buffer + 5;
            while (*numeric_value == ' ')
                numeric_value++;
            numeric_value[strcspn(numeric_value, "\r\n")] = '\0';
            if (network_name != NULL) {
                strncpy(network_name, numeric_value, MAXIMUM_NETWORK_NAME_LENGTH - 1);
                network_name[MAXIMUM_NETWORK_NAME_LENGTH - 1] = '\0';
            }
            network_name_found = true;

        } else if (strncmp(line_buffer, "PSWD:", 5) == 0) {
            char *numeric_value = line_buffer + 5;
            while (*numeric_value == ' ')
                numeric_value++;
            numeric_value[strcspn(numeric_value, "\r\n")] = '\0';
            if (network_password != NULL) {
                strncpy(network_password, numeric_value, MAXIMUM_PASSWORD_LENGTH - 1);
                network_password[MAXIMUM_PASSWORD_LENGTH - 1] = '\0';
            }
            network_password_found = true;

        } else if (strncmp(line_buffer, "TOKEN:", 6) == 0) {
            char *numeric_value = line_buffer + 6;
            while (*numeric_value == ' ')
                numeric_value++;
            numeric_value[strcspn(numeric_value, "\r\n")] = '\0';
            if (device_token != NULL) {
                strncpy(device_token, numeric_value, MAXIMUM_TOKEN_LENGTH - 1);
                device_token[MAXIMUM_TOKEN_LENGTH - 1] = '\0';
            }
            device_token_found = true;

        } else if (strncmp(line_buffer, "PIN:", 4) == 0) {
            char *numeric_value = line_buffer + 4;
            while (*numeric_value == ' ')
                numeric_value++;
            numeric_value[strcspn(numeric_value, "\r\n")] = '\0';
            if (security_pin != NULL) {
                strncpy(security_pin, numeric_value, MAXIMUM_PIN_LENGTH - 1);
                security_pin[MAXIMUM_PIN_LENGTH - 1] = '\0';
            }
            security_pin_found = true;
        }
    }

    fclose(configuration_file);
    xSemaphoreGive(storage_mutex);

    if (!device_token_found && device_token != NULL) {
        strncpy(device_token, CONFIG_VWRM_DEFAULT_TB_TOKEN, MAXIMUM_TOKEN_LENGTH - 1);
        device_token[MAXIMUM_TOKEN_LENGTH - 1] = '\0';
    }

    if (!security_pin_found && security_pin != NULL) {
        strncpy(security_pin, CONFIG_VWRM_DEFAULT_SECURITY_PIN, MAXIMUM_PIN_LENGTH - 1);
        security_pin[MAXIMUM_PIN_LENGTH - 1] = '\0';
    }

    return (network_name_found && network_password_found);
}

bool read_access_point_configuration(char *access_point_network_name, char *access_point_password) {
    ensure_storage_mutex();
    xSemaphoreTake(storage_mutex, portMAX_DELAY);

    if (access_point_network_name) {
        strncpy(access_point_network_name, FALLBACK_ACCESS_POINT_NAME, MAXIMUM_NETWORK_NAME_LENGTH - 1);
        access_point_network_name[MAXIMUM_NETWORK_NAME_LENGTH - 1] = '\0';
    }
    if (access_point_password) {
        strncpy(access_point_password, FALLBACK_ACCESS_POINT_PASSWORD, MAXIMUM_PASSWORD_LENGTH - 1);
        access_point_password[MAXIMUM_PASSWORD_LENGTH - 1] = '\0';
    }

    FILE *file = fopen(CONFIGURATION_FILE_PATH, "r");
    if (file == NULL) {
        xSemaphoreGive(storage_mutex);
        return false;
    }

    char line[160];
    while (fgets(line, sizeof(line), file) != NULL) {
        if (strncmp(line, "AP_SSID:", 8) == 0 && access_point_network_name != NULL) {
            char *numeric_value = line + 8;
            while (*numeric_value == ' ')
                numeric_value++;
            numeric_value[strcspn(numeric_value, "\r\n")] = '\0';
            if (strlen(numeric_value) > 0) {
                strncpy(access_point_network_name, numeric_value, MAXIMUM_NETWORK_NAME_LENGTH - 1);
                access_point_network_name[MAXIMUM_NETWORK_NAME_LENGTH - 1] = '\0';
            }
        } else if (strncmp(line, "AP_PSWD:", 8) == 0 && access_point_password != NULL) {
            char *numeric_value = line + 8;
            while (*numeric_value == ' ')
                numeric_value++;
            numeric_value[strcspn(numeric_value, "\r\n")] = '\0';
            if (strlen(numeric_value) >= 8) {
                strncpy(access_point_password, numeric_value, MAXIMUM_PASSWORD_LENGTH - 1);
                access_point_password[MAXIMUM_PASSWORD_LENGTH - 1] = '\0';
            }
        }
    }

    fclose(file);
    xSemaphoreGive(storage_mutex);
    return true;
}

bool write_stored_configuration(const char *network_name, const char *network_password,
                                const char *device_token, const char *security_pin) {
    if (network_name == NULL || network_password == NULL) {
        return false;
    }

    char current_ssid[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char current_network_password[MAXIMUM_PASSWORD_LENGTH] = {0};
    char current_token[MAXIMUM_TOKEN_LENGTH] = {0};
    char current_pin[MAXIMUM_PIN_LENGTH] = {0};
    char current_access_point_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char current_access_point_password[MAXIMUM_PASSWORD_LENGTH] = {0};

    strncpy(current_token, CONFIG_VWRM_DEFAULT_TB_TOKEN, MAXIMUM_TOKEN_LENGTH - 1);
    strncpy(current_pin, CONFIG_VWRM_DEFAULT_SECURITY_PIN, MAXIMUM_PIN_LENGTH - 1);
    read_stored_configuration(current_ssid, current_network_password, current_token, current_pin);
    read_access_point_configuration(current_access_point_name, current_access_point_password);

    const char *token_to_save =
        (device_token != NULL && strlen(device_token) > 0) ? device_token : current_token;
    const char *pin_to_save = (security_pin != NULL && strlen(security_pin) > 0) ? security_pin : current_pin;

    ensure_storage_mutex();
    xSemaphoreTake(storage_mutex, portMAX_DELAY);

    FILE *configuration_file = fopen(CONFIGURATION_FILE_PATH, "w");
    if (configuration_file == NULL) {
        xSemaphoreGive(storage_mutex);
        return false;
    }

    fprintf(configuration_file, "SSID: %s\n", network_name);
    fprintf(configuration_file, "PSWD: %s\n", network_password);
    fprintf(configuration_file, "TOKEN: %s\n", token_to_save);
    fprintf(configuration_file, "PIN: %s\n", pin_to_save);
    fprintf(configuration_file, "AP_SSID: %s\n", current_access_point_name);
    fprintf(configuration_file, "AP_PSWD: %s\n", current_access_point_password);

    fclose(configuration_file);
    xSemaphoreGive(storage_mutex);

    ESP_LOGI(LOG_SOURCE, "Configuracion central guardada para red: %s", network_name);
    return true;
}

bool write_access_point_configuration(const char *access_point_network_name,
                                      const char *access_point_password) {
    char ssid[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char network_password_buffer[MAXIMUM_PASSWORD_LENGTH] = {0};
    char token[MAXIMUM_TOKEN_LENGTH] = {0};
    char pin[MAXIMUM_PIN_LENGTH] = {0};
    char existing_access_point_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char existing_access_point_password[MAXIMUM_PASSWORD_LENGTH] = {0};

    read_stored_configuration(ssid, network_password_buffer, token, pin);
    read_access_point_configuration(existing_access_point_network_name, existing_access_point_password);

    const char *selected_access_point_name =
        (access_point_network_name != NULL && strlen(access_point_network_name) > 0)
            ? access_point_network_name
            : existing_access_point_network_name;
    const char *selected_access_point_password =
        (access_point_password != NULL && strlen(access_point_password) >= 8)
            ? access_point_password
            : existing_access_point_password;

    ensure_storage_mutex();
    xSemaphoreTake(storage_mutex, portMAX_DELAY);

    FILE *file = fopen(CONFIGURATION_FILE_PATH, "w");
    if (file == NULL) {
        xSemaphoreGive(storage_mutex);
        return false;
    }

    fprintf(file, "SSID: %s\n", ssid);
    fprintf(file, "PSWD: %s\n", network_password_buffer);
    fprintf(file, "TOKEN: %s\n", token);
    fprintf(file, "PIN: %s\n", pin);
    fprintf(file, "AP_SSID: %s\n", selected_access_point_name);
    fprintf(file, "AP_PSWD: %s\n", selected_access_point_password);

    fclose(file);
    xSemaphoreGive(storage_mutex);
    return true;
}

bool update_stored_security_pin(const char *new_security_pin) {
    if (new_security_pin == NULL || strlen(new_security_pin) == 0 ||
        strlen(new_security_pin) >= MAXIMUM_PIN_LENGTH) {
        return false;
    }

    char current_ssid[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char current_network_password[MAXIMUM_PASSWORD_LENGTH] = {0};
    char current_token[MAXIMUM_TOKEN_LENGTH] = {0};
    char current_pin[MAXIMUM_PIN_LENGTH] = {0};

    if (!read_stored_configuration(current_ssid, current_network_password, current_token, current_pin)) {
        return false;
    }

    return write_stored_configuration(current_ssid, current_network_password, current_token,
                                      new_security_pin);
}

bool normalize_node_identifier(const char *raw_identifier, char *normalized_out, size_t buffer_capacity) {
    if (raw_identifier == NULL || normalized_out == NULL || buffer_capacity < 16) {
        return false;
    }

    char upper[24] = {0};
    size_t j = 0;
    for (size_t i = 0; raw_identifier[i] != '\0' && j < sizeof(upper) - 1; i++) {
        upper[j++] = (char)toupper((unsigned char)raw_identifier[i]);
    }

    const char *matched = NULL;
    if (strstr(upper, "PUERTA") != NULL) {
        matched = "NODO_PUERTA";
    } else if (strstr(upper, "PASTILLERO") != NULL) {
        matched = "NODO_PASTILLERO";
    } else if (strstr(upper, "CAIDA") != NULL) {
        matched = "NODO_CAIDAS";
    } else if (strstr(upper, "BANO") != NULL || strstr(upper, "BAÑO") != NULL) {
        matched = "NODO_BANO";
    } else if (strstr(upper, "VOZ") != NULL) {
        matched = "NODO_VOZ";
    }

    if (matched == NULL) {
        return false;
    }

    strncpy(normalized_out, matched, buffer_capacity - 1);
    normalized_out[buffer_capacity - 1] = '\0';
    return true;
}

bool queue_satellite_credentials(const char *raw_node_id, const char *ssid, const char *password,
                                 const char *token) {
    char node_id[20];
    if (!normalize_node_identifier(raw_node_id, node_id, sizeof(node_id))) {
        ESP_LOGW(LOG_SOURCE, "ID de nodo desconocido para cola: '%s'", raw_node_id ? raw_node_id : "NULL");
        return false;
    }

    ensure_storage_mutex();
    xSemaphoreTake(storage_mutex, portMAX_DELAY);

    satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES];
    load_all_satellite_entries_locked(entries);

    for (int i = 0; i < MAXIMUM_SATELLITE_NODES; i++) {
        if (strcmp(entries[i].node_id, node_id) == 0) {
            entries[i].pending = true;
            if (ssid != NULL && strlen(ssid) > 0) {
                strncpy(entries[i].ssid, ssid, MAXIMUM_NETWORK_NAME_LENGTH - 1);
                entries[i].ssid[MAXIMUM_NETWORK_NAME_LENGTH - 1] = '\0';
            }
            if (password != NULL) {
                strncpy(entries[i].password, password, MAXIMUM_PASSWORD_LENGTH - 1);
                entries[i].password[MAXIMUM_PASSWORD_LENGTH - 1] = '\0';
            }
            if (token != NULL && strlen(token) > 0) {
                strncpy(entries[i].token, token, MAXIMUM_TOKEN_LENGTH - 1);
                entries[i].token[MAXIMUM_TOKEN_LENGTH - 1] = '\0';
            }
            break;
        }
    }

    save_all_satellite_entries_locked(entries);
    xSemaphoreGive(storage_mutex);

    ESP_LOGI(LOG_SOURCE, "Credenciales encoladas en SPIFFS para %s (SSID=%s)", node_id, ssid ? ssid : "");
    return true;
}

bool read_satellite_credentials(const char *raw_node_id, satellite_credentials_entry_t *entry_out,
                                bool mark_as_delivered) {
    char node_id[20];
    if (!normalize_node_identifier(raw_node_id, node_id, sizeof(node_id))) {
        return false;
    }

    ensure_storage_mutex();
    xSemaphoreTake(storage_mutex, portMAX_DELAY);

    satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES];
    load_all_satellite_entries_locked(entries);

    bool found = false;
    for (int i = 0; i < MAXIMUM_SATELLITE_NODES; i++) {
        if (strcmp(entries[i].node_id, node_id) == 0) {
            if (entry_out != NULL) {
                *entry_out = entries[i];
            }
            if (mark_as_delivered && entries[i].pending) {
                entries[i].pending = false;
                save_all_satellite_entries_locked(entries);
                ESP_LOGI(LOG_SOURCE, "Credenciales entregadas al nodo %s; marcadas como completadas",
                         node_id);
            }
            found = true;
            break;
        }
    }

    xSemaphoreGive(storage_mutex);
    return found;
}

void read_all_satellite_entries(satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES]) {
    ensure_storage_mutex();
    xSemaphoreTake(storage_mutex, portMAX_DELAY);
    load_all_satellite_entries_locked(entries);
    xSemaphoreGive(storage_mutex);
}

static bool write_satellite_key(char *key_out, size_t buffer_capacity) {
    char key[SATELLITE_KEY_LENGTH + 1];
    static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";

    for (int i = 0; i < SATELLITE_KEY_LENGTH; i++) {
        key[i] = alphabet[esp_random() % (sizeof(alphabet) - 1)];
    }
    key[SATELLITE_KEY_LENGTH] = '\0';

    FILE *file = fopen(SATELLITE_KEY_FILE_PATH, "w");
    if (file == NULL) {
        return false;
    }
    fprintf(file, "%s\n", key);
    fclose(file);

    if (key_out != NULL && buffer_capacity > SATELLITE_KEY_LENGTH) {
        strcpy(key_out, key);
    }
    ESP_LOGI(LOG_SOURCE, "Nueva clave de nodos satelite generada");
    return true;
}

bool read_satellite_key(char *key_out, size_t buffer_capacity) {
    if (key_out == NULL || buffer_capacity <= SATELLITE_KEY_LENGTH) {
        return false;
    }

    FILE *file = fopen(SATELLITE_KEY_FILE_PATH, "r");
    if (file != NULL) {
        char line[40] = {0};
        if (fgets(line, sizeof(line), file) != NULL) {
            line[strcspn(line, "\r\n")] = '\0';
            if (strlen(line) == SATELLITE_KEY_LENGTH) {
                strcpy(key_out, line);
                fclose(file);
                return true;
            }
        }
        fclose(file);
    }

    return write_satellite_key(key_out, buffer_capacity);
}

bool regenerate_satellite_key(char *key_out, size_t buffer_capacity) {
    return write_satellite_key(key_out, buffer_capacity);
}
