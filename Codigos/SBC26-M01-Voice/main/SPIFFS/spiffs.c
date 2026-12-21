#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_log.h>
#include "sdkconfig.h"
#include "spiffs.h"

static const char *LOG_SOURCE = "SPIFFS";

static bool file_is_empty(const char *web_route) {
    FILE *storage_file;

    storage_file = fopen(web_route, "r");

    if (storage_file == NULL) {
        return true;
    }

    int x = fgetc(storage_file);

    fclose(storage_file);

    return (x == EOF);
}

static char *get_line_value(char *input_line, const char *provisioning_key) {
    size_t length = strlen(provisioning_key);

    if (strncmp(input_line, provisioning_key, length) != 0) {
        return NULL;
    }

    char *extracted_value = input_line + length;

    while (*extracted_value == ' ') {
        extracted_value++;
    }

    extracted_value[strcspn(extracted_value, "\r\n")] = '\0';

    return extracted_value;
}

static bool read_credentials_file(const char *web_route, char *SSID, char *password, char *token, char *pin) {

    FILE *settings_file;
    char input_line[160];
    char *extracted_value;

    bool network_identifier_found = false;
    bool stored_password_found = false;

    settings_file = fopen(web_route, "r");

    if (settings_file == NULL) {

        return false;
    }

    while (fgets(input_line, sizeof(input_line), settings_file) != NULL) {
        if ((extracted_value = get_line_value(input_line, "SSID:")) != NULL) {

            if (SSID != NULL) {
                strncpy(SSID, extracted_value, MAXIMUM_NETWORK_NAME_LENGTH - 1);
                SSID[MAXIMUM_NETWORK_NAME_LENGTH - 1] = '\0';
            }

            network_identifier_found = true;

        } else if ((extracted_value = get_line_value(input_line, "PSWD:")) != NULL) {

            if (password != NULL) {
                strncpy(password, extracted_value, MAXIMUM_PASSWORD_LENGTH - 1);
                password[MAXIMUM_PASSWORD_LENGTH - 1] = '\0';
            }

            stored_password_found = true;

        } else if ((extracted_value = get_line_value(input_line, "TOKEN:")) != NULL) {

            if (token != NULL) {
                strncpy(token, extracted_value, MAXIMUM_TOKEN_LENGTH - 1);
                token[MAXIMUM_TOKEN_LENGTH - 1] = '\0';
            }

        } else if ((extracted_value = get_line_value(input_line, "PIN:")) != NULL) {

            if (pin != NULL) {
                strncpy(pin, extracted_value, MAXIMUM_PIN_LENGTH - 1);
                pin[MAXIMUM_PIN_LENGTH - 1] = '\0';
            }
        }
    }

    fclose(settings_file);

    return (network_identifier_found && stored_password_found);
}

bool read_stored_configuration(char *SSID, char *password, char *token, char *pin) {

    if (SSID != NULL) {
        SSID[0] = '\0';
    }
    if (password != NULL) {
        password[0] = '\0';
    }
    if (token != NULL) {
        token[0] = '\0';
    }
    if (pin != NULL) {
        snprintf(pin, MAXIMUM_PIN_LENGTH, "%s", CONFIG_PIN_INICIAL_CUIDADOR);
    }

    if (!read_credentials_file(CONFIGURATION_FILE, SSID, password, token, pin)) {

        ESP_LOGE(LOG_SOURCE, "Configuracion no encontrada en %s", CONFIGURATION_FILE);

        return false;
    }

    if (pin != NULL && pin[0] == '\0') {
        snprintf(pin, MAXIMUM_PIN_LENGTH, "%s", CONFIG_PIN_INICIAL_CUIDADOR);
    }

    return true;
}

static bool write_credentials_file(const char *SSID, const char *password, const char *token,
                                   const char *pin) {

    FILE *settings_file = fopen(CONFIGURATION_FILE, "w");

    if (settings_file == NULL) {

        ESP_LOGE(LOG_SOURCE, "No se ha podido abrir el archivo de configuracion");

        return false;
    }

    fprintf(settings_file, "SSID: %s\n", SSID);
    fprintf(settings_file, "PSWD: %s\n", password);
    fprintf(settings_file, "TOKEN: %s\n", token);
    fprintf(settings_file, "PIN: %s\n", pin);

    fclose(settings_file);

    return true;
}

bool write_stored_configuration(const char *SSID, const char *password, const char *token, const char *pin) {

    char saved_token[MAXIMUM_TOKEN_LENGTH] = {0};
    char saved_pin[MAXIMUM_PIN_LENGTH] = {0};

    if (SSID == NULL || password == NULL || strlen(SSID) >= MAXIMUM_NETWORK_NAME_LENGTH ||
        strlen(password) >= MAXIMUM_PASSWORD_LENGTH) {

        ESP_LOGE(LOG_SOURCE, "SSID o password no validos");

        return false;
    }

    read_stored_configuration(NULL, NULL, saved_token, saved_pin);

    if (token != NULL && token[0] != '\0') {
        if (strlen(token) >= MAXIMUM_TOKEN_LENGTH) {

            return false;
        }
        strcpy(saved_token, token);
    }

    if (pin != NULL && pin[0] != '\0') {
        if (strlen(pin) >= MAXIMUM_PIN_LENGTH) {

            return false;
        }
        strcpy(saved_pin, pin);
    }

    return write_credentials_file(SSID, password, saved_token, saved_pin);
}

bool update_stored_security_pin(const char *replacement_pin) {

    char SSID[MAXIMUM_NETWORK_NAME_LENGTH];
    char password[MAXIMUM_PASSWORD_LENGTH];

    if (replacement_pin == NULL || replacement_pin[0] == '\0' ||
        strlen(replacement_pin) >= MAXIMUM_PIN_LENGTH) {

        return false;
    }

    read_stored_configuration(SSID, password, NULL, NULL);

    return write_stored_configuration(SSID, password, NULL, replacement_pin);
}

bool update_stored_device_token(const char *replacement_token) {

    char SSID[MAXIMUM_NETWORK_NAME_LENGTH];
    char password[MAXIMUM_PASSWORD_LENGTH];

    if (replacement_token == NULL || replacement_token[0] == '\0' ||
        strlen(replacement_token) >= MAXIMUM_TOKEN_LENGTH) {

        return false;
    }

    read_stored_configuration(SSID, password, NULL, NULL);

    return write_stored_configuration(SSID, password, replacement_token, NULL);
}

bool read_wireless_configuration(char *SSID, char *password) {

    return read_stored_configuration(SSID, password, NULL, NULL);
}

void create_configuration_file(void) {

    char SSID[MAXIMUM_NETWORK_NAME_LENGTH];
    char password[MAXIMUM_PASSWORD_LENGTH];

    if (!file_is_empty(CONFIGURATION_FILE) &&
        read_credentials_file(CONFIGURATION_FILE, NULL, NULL, NULL, NULL)) {

        return;
    }

    if (read_credentials_file(OLD_CONFIGURATION_FILE, SSID, password, NULL, NULL)) {
        ESP_LOGI(LOG_SOURCE, "Se importa la configuracion WiFi del archivo antiguo");
    } else {
        snprintf(SSID, sizeof(SSID), "%s", CONFIG_WIFI_SSID_INICIAL);
        snprintf(password, sizeof(password), "%s", CONFIG_WIFI_PASSWORD_INICIAL);
    }

    write_credentials_file(SSID, password, CONFIG_TOKEN_INICIAL, CONFIG_PIN_INICIAL_CUIDADOR);
}
