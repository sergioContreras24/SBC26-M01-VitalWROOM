#include <stdbool.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "provisioning.h"
#include "sdkconfig.h"
#include "spiffs.h"
#include "WiFi.h"

#define MAXIMUM_FAILED_ATTEMPTS 5
#define LOCKOUT_MICROSECONDS (60LL * 1000 * 1000)
#define RESTART_DELAY_MICROSECONDS (1000LL * 1000)
#define MAXIMUM_MESSAGE_LENGTH 256

static const char *LOG_SOURCE = "PROVISIONING";
static uint8_t failed_attempts;
static int64_t locked_until_microseconds;
static httpd_handle_t provisioning_web_server;
static esp_timer_handle_t restart_timer;
static StaticSemaphore_t memory_mutex;
static SemaphoreHandle_t mutex;

static char *next_field(char **cursor) {
    char *field = *cursor;
    if (field != NULL) {
        char *separator = strchr(field, ';');
        if (separator != NULL) {
            *separator++ = '\0';
        }
        *cursor = separator;
    }
    return field;
}

static void restart_callback(void *callback_argument) {
    esp_restart();
}

void provisioning_init(void) {
    mutex = xSemaphoreCreateMutexStatic(&memory_mutex);
    const esp_timer_create_args_t task_parameters = {.callback = restart_callback, .name = "reinicio"};
    ESP_ERROR_CHECK(esp_timer_create(&task_parameters, &restart_timer));
}

void provisioning_restart_soon(void) {
    esp_err_t operation_outcome = esp_timer_start_once(restart_timer, RESTART_DELAY_MICROSECONDS);
    if (operation_outcome != ESP_OK && operation_outcome != ESP_ERR_INVALID_STATE) {
        esp_restart();
    }
}

static provisioning_result_t process_message_locked(char *message_text, bool received_by_bluetooth) {
    int64_t current_instant_microseconds = esp_timer_get_time();
    if (locked_until_microseconds != 0) {
        if (current_instant_microseconds < locked_until_microseconds) {
            return PROVISIONING_LOCKED;
        }
        locked_until_microseconds = 0;
        failed_attempts = 0;
    }

    message_text[strcspn(message_text, "\r\n")] = '\0';
    char *cursor = message_text;
    const char *pin = next_field(&cursor);
    if (pin == NULL || strcmp(pin, CONFIG_VWRM_SECURITY_PIN) != 0) {
        if (++failed_attempts >= MAXIMUM_FAILED_ATTEMPTS) {
            locked_until_microseconds = current_instant_microseconds + LOCKOUT_MICROSECONDS;
            ESP_LOGW(LOG_SOURCE, "Demasiados intentos. Bloqueado 60 s");
        }
        return PROVISIONING_INCORRECT_PIN;
    }

    failed_attempts = 0;
    const char *ssid = next_field(&cursor);
    if (ssid == NULL || ssid[0] == '\0') {
        return PROVISIONING_INVALID_FORMAT;
    }

    if (strncmp(ssid, "TOKEN:", 6) == 0 && cursor == NULL) {
        const char *token = ssid + 6;
        if (token[0] == '\0' || strlen(token) >= MAXIMUM_TOKEN_LENGTH) {
            return PROVISIONING_INVALID_FORMAT;
        }

        char saved_network[MAXIMUM_NETWORK_NAME_LENGTH];
        char saved_key[MAXIMUM_PASSWORD_LENGTH];
        return read_wireless_configuration(saved_network, saved_key) &&
                       write_stored_configuration(saved_network, saved_key, token)
                   ? PROVISIONING_OK
                   : PROVISIONING_STORAGE_ERROR;
    }

    const char *provisioning_key = next_field(&cursor);
    if (strncmp(ssid, "AP:", 3) == 0) {
        const char *access_point_name = ssid + 3;
        size_t key_length = provisioning_key != NULL ? strlen(provisioning_key) : 0;
        if (!received_by_bluetooth || cursor != NULL || key_length < 8 || key_length > 63 ||
            strlen(access_point_name) >= MAXIMUM_NETWORK_NAME_LENGTH) {
            return PROVISIONING_INVALID_FORMAT;
        }
        return wifi_store_backup_access_point(access_point_name, provisioning_key)
                   ? PROVISIONING_OK
                   : PROVISIONING_STORAGE_ERROR;
    }

    const char *token = next_field(&cursor);
    if (cursor != NULL || strlen(ssid) >= MAXIMUM_NETWORK_NAME_LENGTH ||
        (provisioning_key != NULL && strlen(provisioning_key) >= MAXIMUM_PASSWORD_LENGTH) ||
        (token != NULL && strlen(token) >= MAXIMUM_TOKEN_LENGTH)) {
        return PROVISIONING_INVALID_FORMAT;
    }

    return write_stored_configuration(ssid, provisioning_key != NULL ? provisioning_key : "", token)
               ? PROVISIONING_OK
               : PROVISIONING_STORAGE_ERROR;
}

provisioning_result_t provisioning_process_message(char *message_text, bool received_by_bluetooth) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    provisioning_result_t operation_outcome = process_message_locked(message_text, received_by_bluetooth);
    xSemaphoreGive(mutex);
    return operation_outcome;
}

const char *provisioning_result_text(provisioning_result_t operation_outcome) {
    switch (operation_outcome) {
    case PROVISIONING_OK:
        return "Configuracion guardada. Reiniciando...";
    case PROVISIONING_INCORRECT_PIN:
        return "PIN incorrecto";
    case PROVISIONING_LOCKED:
        return "Demasiados intentos. Espere 1 minuto";
    case PROVISIONING_INVALID_FORMAT:
        return "Use PIN;SSID;PASSWORD[;TOKEN] o PIN;TOKEN:nuevo_token";
    default:
        return "Error al guardar";
    }
}

static esp_err_t configuration_post_handler(httpd_req_t *incoming_request) {
    char content_text[MAXIMUM_MESSAGE_LENGTH];
    size_t length = incoming_request->content_len;
    if (length == 0 || length >= sizeof(content_text)) {
        return httpd_resp_send_err(incoming_request, HTTPD_400_BAD_REQUEST, "Cuerpo vacio o demasiado largo");
    }

    size_t received_count = 0;
    while (received_count < length) {
        int fragment =
            httpd_req_recv(incoming_request, content_text + received_count, length - received_count);
        if (fragment <= 0) {
            return httpd_resp_send_err(incoming_request, HTTPD_400_BAD_REQUEST, "Cuerpo incompleto");
        }
        received_count += fragment;
    }
    if (memchr(content_text, '\0', length) != NULL) {
        return httpd_resp_send_err(incoming_request, HTTPD_400_BAD_REQUEST, "Cuerpo invalido");
    }
    content_text[length] = '\0';

    provisioning_result_t operation_outcome = provisioning_process_message(content_text, false);
    const char *text_value = provisioning_result_text(operation_outcome);
    if (operation_outcome == PROVISIONING_OK) {
        esp_err_t reply = httpd_resp_sendstr(incoming_request, text_value);
        provisioning_restart_soon();
        return reply;
    }
    if (operation_outcome == PROVISIONING_INVALID_FORMAT) {
        return httpd_resp_send_err(incoming_request, HTTPD_400_BAD_REQUEST, text_value);
    }
    if (operation_outcome == PROVISIONING_STORAGE_ERROR) {
        return httpd_resp_send_err(incoming_request, HTTPD_500_INTERNAL_SERVER_ERROR, text_value);
    }
    return httpd_resp_send_err(incoming_request, HTTPD_401_UNAUTHORIZED, text_value);
}

void provisioning_start_http(void) {
    if (provisioning_web_server != NULL) {
        return;
    }

    httpd_config_t settings = HTTPD_DEFAULT_CONFIG();
    if (httpd_start(&provisioning_web_server, &settings) != ESP_OK) {
        return;
    }

    const httpd_uri_t uri_config = {
        .uri = "/config", .method = HTTP_POST, .handler = configuration_post_handler};
    if (httpd_register_uri_handler(provisioning_web_server, &uri_config) != ESP_OK) {
        httpd_stop(provisioning_web_server);
        provisioning_web_server = NULL;
        return;
    }
    ESP_LOGI(LOG_SOURCE, "Portal de configuracion activo en /config");
}
