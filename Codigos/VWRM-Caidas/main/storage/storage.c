#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_spiffs.h"
#include "sdkconfig.h"

#include "storage.h"

#include "text.h"

#define SPIFFS_BASE_PATH "/spiffs"
#define SPIFFS_MAXIMUM_OPEN_FILES 6

#define CREDENTIALS_FILE "/spiffs/config.txt"

#define LINE_BUFFER_SIZE 128

static const char *TAG = "SPIFFS";

static bool file_is_empty(const char *path)
{
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        return true;
    }

    int first_character = fgetc(file);
    fclose(file);

    return first_character == EOF;
}

static char *get_value_after_key(char *line, const char *key)
{
    size_t key_length = strlen(key);

    if (strncmp(line, key, key_length) != 0) {
        return NULL;
    }

    char *value = line + key_length;

    while (*value == ' ') {
        value++;
    }

    value[strcspn(value, "\r\n")] = '\0';

    return value;
}

static bool write_credentials_file(const char *ssid, const char *password, const char *token)
{
    FILE *file = fopen(CREDENTIALS_FILE, "w");

    if (file == NULL) {
        ESP_LOGE(TAG, "No se ha podido abrir el archivo de credenciales");

        return false;
    }

    fprintf(file, "SSID: %s\n", ssid);
    fprintf(file, "PSWD: %s\n", password);
    fprintf(file, "TOKEN: %s\n", token);
    fclose(file);

    return true;
}

static void create_default_files(void)
{
    if (file_is_empty(CREDENTIALS_FILE)) {
        write_credentials_file("", "", "");

        return;
    }

    if (!storage_read_credentials(NULL, NULL, NULL)) {
        ESP_LOGW(TAG, "Archivo de credenciales corrupto o incompleto. Regenerando...");
        write_credentials_file("", "", "");
    }
}

void storage_initialize(void)
{
    esp_vfs_spiffs_conf_t configuration = {
        .base_path = SPIFFS_BASE_PATH,
        .partition_label = NULL,
        .max_files = SPIFFS_MAXIMUM_OPEN_FILES,
        .format_if_mount_failed = true,
    };

    if (esp_vfs_spiffs_register(&configuration) != ESP_OK) {
        ESP_LOGE(TAG, "No se ha podido montar SPIFFS");
    }

    create_default_files();
}

bool storage_read_credentials(char *ssid, char *password, char *token)
{
    FILE *file = fopen(CREDENTIALS_FILE, "r");
    char line[LINE_BUFFER_SIZE];
    bool ssid_found = false;
    bool password_found = false;

    if (token != NULL) {
        token[0] = '\0';
    }

    if (file == NULL) {
        ESP_LOGE(TAG, "No se ha podido abrir el archivo de credenciales");

        return false;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        char *value;

        if ((value = get_value_after_key(line, "SSID:")) != NULL) {
            if (ssid != NULL) {
                text_copy(ssid, SSID_BUFFER_SIZE, value);
            }
            ssid_found = true;
        } else if ((value = get_value_after_key(line, "PSWD:")) != NULL) {
            if (password != NULL) {
                text_copy(password, PASSWORD_BUFFER_SIZE, value);
            }
            password_found = true;
        } else if ((value = get_value_after_key(line, "TOKEN:")) != NULL) {
            if (token != NULL) {
                text_copy(token, TOKEN_BUFFER_SIZE, value);
            }
        }
    }

    fclose(file);

    if (!ssid_found || !password_found) {
        ESP_LOGE(TAG, "Configuracion WiFi no encontrada");

        return false;
    }

    return true;
}

bool storage_write_credentials(const char *ssid, const char *password, const char *token)
{
    char token_to_store[TOKEN_BUFFER_SIZE];

    if (ssid == NULL || password == NULL) {
        ESP_LOGE(TAG, "SSID o password no validos");

        return false;
    }

    if (token != NULL && token[0] != '\0') {
        text_copy(token_to_store, sizeof(token_to_store), token);
    } else {
        storage_read_credentials(NULL, NULL, token_to_store);
    }

    if (!write_credentials_file(ssid, password, token_to_store)) {
        return false;
    }

    ESP_LOGI(TAG, "Nueva configuracion guardada, SSID: %s", ssid);

    return true;
}
