#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "esp_log.h"
#include "esp_spiffs.h"
#include "sdkconfig.h"

#include "storage.h"

#include "text.h"

#define SPIFFS_BASE_PATH "/spiffs"
#define SPIFFS_MAXIMUM_OPEN_FILES 6

#define CREDENTIALS_FILE "/spiffs/configuracion_wifi.txt"
#define DISPENSER_STATE_FILE "/spiffs/pastillero.txt"
#define PENDING_INTAKE_FILE "/spiffs/pendiente.txt"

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
    }

    if (file_is_empty(DISPENSER_STATE_FILE)) {
        storage_write_dispenser_state(CONFIG_DEFAULT_SCHEDULE, CONFIG_DEFAULT_DOSES, CONFIG_TRAY_SECTIONS);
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

bool storage_read_dispenser_state(char *schedule, char *doses, uint8_t *remaining_doses)
{
    FILE *file = fopen(DISPENSER_STATE_FILE, "r");
    char line[LINE_BUFFER_SIZE];
    bool schedule_found = false;
    bool doses_found = false;
    bool remaining_found = false;

    if (file == NULL) {
        ESP_LOGE(TAG, "No se ha podido abrir el archivo del pastillero");

        return false;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        char *value;

        if ((value = get_value_after_key(line, "HORARIOS:")) != NULL) {
            text_copy(schedule, SCHEDULE_TEXT_BUFFER_SIZE, value);
            schedule_found = true;
        } else if ((value = get_value_after_key(line, "DOSIS:")) != NULL) {
            text_copy(doses, DOSES_TEXT_BUFFER_SIZE, value);
            doses_found = true;
        } else if ((value = get_value_after_key(line, "RESTANTES:")) != NULL) {
            *remaining_doses = (uint8_t)atoi(value);
            remaining_found = true;
        }
    }

    fclose(file);

    if (!schedule_found || !doses_found || !remaining_found) {
        ESP_LOGE(TAG, "Configuracion del pastillero no encontrada");

        return false;
    }

    return true;
}

bool storage_write_dispenser_state(const char *schedule, const char *doses, uint8_t remaining_doses)
{
    if (schedule == NULL || doses == NULL) {
        ESP_LOGE(TAG, "Horarios o dosis no validos");

        return false;
    }

    FILE *file = fopen(DISPENSER_STATE_FILE, "w");

    if (file == NULL) {
        ESP_LOGE(TAG, "No se ha podido abrir el archivo del pastillero");

        return false;
    }

    fprintf(file, "HORARIOS: %s\n", schedule);
    fprintf(file, "DOSIS: %s\n", doses);
    fprintf(file, "RESTANTES: %u\n", remaining_doses);
    fclose(file);

    return true;
}

bool storage_write_pending_intake(uint8_t doses)
{
    FILE *file = fopen(PENDING_INTAKE_FILE, "w");

    if (file == NULL) {
        ESP_LOGE(TAG, "No se ha podido guardar la toma pendiente");

        return false;
    }

    fprintf(file, "DOSIS: %u\n", doses);
    fclose(file);

    return true;
}

bool storage_read_pending_intake(uint8_t *doses)
{
    FILE *file = fopen(PENDING_INTAKE_FILE, "r");
    char line[64];
    bool found = false;

    if (file == NULL) {
        return false;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        char *value = get_value_after_key(line, "DOSIS:");

        if (value != NULL) {
            int doses_read = atoi(value);

            if (doses_read >= 1 && doses_read <= UINT8_MAX) {
                *doses = (uint8_t)doses_read;
                found = true;
            }
        }
    }

    fclose(file);

    return found;
}

void storage_clear_pending_intake(void)
{
    unlink(PENDING_INTAKE_FILE);
}
