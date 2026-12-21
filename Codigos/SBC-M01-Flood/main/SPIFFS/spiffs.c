#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "spiffs.h"

static const char *LOG_SOURCE = "SPIFFS";

static void write_default_configuration(void) {
    FILE *configuration_file = fopen(CONFIGURATION_FILE, "w");

    if (configuration_file == NULL) {
        ESP_LOGE(LOG_SOURCE, "No se pudo crear el archivo de configuracion por defecto");
        return;
    }

    fprintf(configuration_file, "SSID: %s\n", CONFIG_VWRM_DEFAULT_WIFI_SSID);
    fprintf(configuration_file, "PSWD: %s\n", CONFIG_VWRM_DEFAULT_WIFI_PASSWORD);
    fprintf(configuration_file, "TOKEN: %s\n", CONFIG_VWRM_DEFAULT_TB_TOKEN);

    fclose(configuration_file);
    ESP_LOGI(LOG_SOURCE, "Configuracion inicial escrita en SPIFFS desde menuconfig");
}

void create_configuration_file(void) {
    FILE *configuration_file = fopen(CONFIGURATION_FILE, "r");

    if (configuration_file == NULL) {
        write_default_configuration();
        return;
    }

    int first_character = fgetc(configuration_file);
    fclose(configuration_file);

    if (first_character == EOF) {
        write_default_configuration();
        return;
    }

    char test_network_name[MAXIMUM_NETWORK_NAME_LENGTH];
    char test_password[MAXIMUM_PASSWORD_LENGTH];
    char test_token[MAXIMUM_TOKEN_LENGTH];

    if (!read_stored_configuration(test_network_name, test_password, test_token)) {
        ESP_LOGW(LOG_SOURCE, "Archivo corrupto o incompleto. Regenerando...");
        write_default_configuration();
    }
}

bool read_stored_configuration(char *ssid, char *password, char *token) {
    FILE *configuration_file = fopen(CONFIGURATION_FILE, "r");
    char line[128];

    bool ssid_found = false;
    bool password_found = false;
    bool token_found = false;

    if (configuration_file == NULL) {
        ESP_LOGE(LOG_SOURCE, "No se ha podido abrir el archivo de configuracion");
        return false;
    }

    while (fgets(line, sizeof(line), configuration_file) != NULL) {
        if (strncmp(line, "SSID:", 5) == 0) {
            char *value = line + 5;
            while (*value == ' ') {
                value++;
            }
            value[strcspn(value, "\r\n")] = '\0';

            if (ssid != NULL) {
                strncpy(ssid, value, MAXIMUM_NETWORK_NAME_LENGTH - 1);
                ssid[MAXIMUM_NETWORK_NAME_LENGTH - 1] = '\0';
            }

            ssid_found = true;

        } else if (strncmp(line, "PSWD:", 5) == 0) {
            char *value = line + 5;
            while (*value == ' ') {
                value++;
            }
            value[strcspn(value, "\r\n")] = '\0';

            if (password != NULL) {
                strncpy(password, value, MAXIMUM_PASSWORD_LENGTH - 1);
                password[MAXIMUM_PASSWORD_LENGTH - 1] = '\0';
            }

            password_found = true;

        } else if (strncmp(line, "TOKEN:", 6) == 0) {
            char *value = line + 6;
            while (*value == ' ') {
                value++;
            }
            value[strcspn(value, "\r\n")] = '\0';

            if (token != NULL) {
                strncpy(token, value, MAXIMUM_TOKEN_LENGTH - 1);
                token[MAXIMUM_TOKEN_LENGTH - 1] = '\0';
            }

            token_found = true;
        }
    }

    fclose(configuration_file);

    if (!token_found && token != NULL) {
        strncpy(token, CONFIG_VWRM_DEFAULT_TB_TOKEN, MAXIMUM_TOKEN_LENGTH - 1);
        token[MAXIMUM_TOKEN_LENGTH - 1] = '\0';
    }

    if (!ssid_found || !password_found) {
        ESP_LOGE(LOG_SOURCE, "Configuracion WiFi no encontrada en el archivo");
        return false;
    }

    return true;
}

bool write_stored_configuration(const char *ssid, const char *password, const char *token) {
    if (ssid == NULL || password == NULL) {
        ESP_LOGE(LOG_SOURCE, "SSID o password no validos");
        return false;
    }

    char token_to_save[MAXIMUM_TOKEN_LENGTH];
    strncpy(token_to_save, CONFIG_VWRM_DEFAULT_TB_TOKEN, MAXIMUM_TOKEN_LENGTH - 1);
    token_to_save[MAXIMUM_TOKEN_LENGTH - 1] = '\0';

    if (token != NULL && strlen(token) > 0) {
        strncpy(token_to_save, token, MAXIMUM_TOKEN_LENGTH - 1);
        token_to_save[MAXIMUM_TOKEN_LENGTH - 1] = '\0';
    } else {
        char unused_network_name[MAXIMUM_NETWORK_NAME_LENGTH];
        char unused_password[MAXIMUM_PASSWORD_LENGTH];
        read_stored_configuration(unused_network_name, unused_password, token_to_save);
    }

    FILE *configuration_file = fopen(CONFIGURATION_FILE, "w");

    if (configuration_file == NULL) {
        ESP_LOGE(LOG_SOURCE, "No se ha podido abrir el archivo para escribir");
        return false;
    }

    fprintf(configuration_file, "SSID: %s\n", ssid);
    fprintf(configuration_file, "PSWD: %s\n", password);
    fprintf(configuration_file, "TOKEN: %s\n", token_to_save);

    fclose(configuration_file);
    ESP_LOGI(LOG_SOURCE, "Nueva configuracion guardada -> SSID: %s", ssid);

    return true;
}

bool read_wireless_configuration(char *ssid, char *password) {
    return read_stored_configuration(ssid, password, NULL);
}
