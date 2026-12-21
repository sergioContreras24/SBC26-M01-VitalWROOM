#include <stdbool.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "provisioning.h"
#include "spiffs.h"
#include "oled.h"

#define MAXIMUM_FAILED_ATTEMPTS 5
#define LOCKOUT_MICROSECONDS (60LL * 1000 * 1000)
#define RESTART_DELAY_MICROSECONDS (1000LL * 1000)
#define MAXIMUM_MESSAGE_LENGTH 256

static const char *LOG_SOURCE = "PROVISIONING";

static uint8_t failed_attempts = 0;
static int64_t locked_until_microseconds = 0;
static httpd_handle_t provisioning_web_server = NULL;

static bool same_text(const char *first_text, const char *second_text) {
    size_t first_length = strlen(first_text);
    size_t second_length = strlen(second_text);
    unsigned char difference = (first_length != second_length);

    for (size_t i = 0; i < first_length; i++) {
        difference |= (unsigned char)(first_text[i] ^ second_text[i % (second_length ? second_length : 1)]);
    }

    return (difference == 0);
}

static char *next_field(char **cursor) {
    char *start_position = *cursor;
    char *separator;

    if (start_position == NULL) {

        return NULL;
    }

    separator = strchr(start_position, ';');

    if (separator != NULL) {
        *separator = '\0';
        *cursor = separator + 1;
    } else {
        *cursor = NULL;
    }

    return start_position;
}

static void restart_callback(void *callback_argument) {
    esp_restart();
}

void provisioning_restart_soon(void) {
    static esp_timer_handle_t timer_handle = NULL;
    const esp_timer_create_args_t task_parameters = {.callback = restart_callback, .name = "reinicio"};

    display_show_message("CONFIGURACION", "Guardada", "Reiniciando...", NULL);

    if (timer_handle == NULL && esp_timer_create(&task_parameters, &timer_handle) != ESP_OK) {
        esp_restart();
    }

    esp_timer_start_once(timer_handle, RESTART_DELAY_MICROSECONDS);
}

provisioning_result_t provisioning_process_message(char *message_text) {
    char saved_pin[MAXIMUM_PIN_LENGTH];
    char *cursor = message_text;
    int64_t current_instant_microseconds = esp_timer_get_time();

    if (locked_until_microseconds != 0) {
        if (current_instant_microseconds < locked_until_microseconds) {
            ESP_LOGW(LOG_SOURCE, "Acceso bloqueado temporalmente por intentos fallidos");

            return PROVISIONING_LOCKED;
        }
        locked_until_microseconds = 0;
        failed_attempts = 0;
    }

    message_text[strcspn(message_text, "\r\n")] = '\0';

    char *pin = next_field(&cursor);
    char *second_item = next_field(&cursor);

    read_stored_configuration(NULL, NULL, NULL, saved_pin);

    if (pin == NULL || !same_text(pin, saved_pin)) {
        if (++failed_attempts >= MAXIMUM_FAILED_ATTEMPTS) {
            locked_until_microseconds = current_instant_microseconds + LOCKOUT_MICROSECONDS;
            ESP_LOGW(LOG_SOURCE, "Demasiados intentos: bloqueado 60 s");
        } else {
            ESP_LOGW(LOG_SOURCE, "Contrasena de cuidador incorrecta (%u/%d)", failed_attempts,
                     MAXIMUM_FAILED_ATTEMPTS);
        }

        return PROVISIONING_INCORRECT_PIN;
    }

    failed_attempts = 0;

    if (second_item == NULL || second_item[0] == '\0') {

        return PROVISIONING_INVALID_FORMAT;
    }

    if (strncmp(second_item, "NEWPIN:", 7) == 0) {

        return update_stored_security_pin(second_item + 7) ? PROVISIONING_OK : PROVISIONING_INVALID_FORMAT;
    }

    if (strncmp(second_item, "TOKEN:", 6) == 0) {

        return update_stored_device_token(second_item + 6) ? PROVISIONING_OK : PROVISIONING_INVALID_FORMAT;
    }

    char *provisioning_key = next_field(&cursor);
    char *token = next_field(&cursor);

    if (provisioning_key == NULL) {

        provisioning_key = "";
    }

    if (strlen(second_item) >= MAXIMUM_NETWORK_NAME_LENGTH ||
        strlen(provisioning_key) >= MAXIMUM_PASSWORD_LENGTH) {

        return PROVISIONING_INVALID_FORMAT;
    }

    ESP_LOGI(LOG_SOURCE, "Guardando red '%s'%s", second_item, (token != NULL) ? " y token nuevo" : "");

    return write_stored_configuration(second_item, provisioning_key, token, NULL)
               ? PROVISIONING_OK
               : PROVISIONING_STORAGE_ERROR;
}

const char *provisioning_result_text(provisioning_result_t operation_outcome) {
    switch (operation_outcome) {
    case PROVISIONING_OK:
        return "Configuracion guardada. Reiniciando...";
    case PROVISIONING_INCORRECT_PIN:
        return "Contrasena de cuidador incorrecta";
    case PROVISIONING_LOCKED:
        return "Demasiados intentos. Espere 1 minuto";
    case PROVISIONING_INVALID_FORMAT:
        return "Formato invalido. Use PIN;SSID;PASSWORD;TOKEN";
    default:
        return "Error al guardar";
    }
}

static esp_err_t configuration_post_handler(httpd_req_t *incoming_request) {
    char content_text[MAXIMUM_MESSAGE_LENGTH];

    if (incoming_request->content_len == 0 || incoming_request->content_len >= sizeof(content_text)) {
        httpd_resp_send_err(incoming_request, HTTPD_400_BAD_REQUEST, "Cuerpo vacio o demasiado largo");

        return ESP_FAIL;
    }

    int received_count = httpd_req_recv(incoming_request, content_text, incoming_request->content_len);

    if (received_count <= 0) {
        httpd_resp_send_err(incoming_request, HTTPD_400_BAD_REQUEST, "Cuerpo vacio");

        return ESP_FAIL;
    }

    content_text[received_count] = '\0';

    provisioning_result_t operation_outcome = provisioning_process_message(content_text);

    if (operation_outcome == PROVISIONING_OK) {
        httpd_resp_sendstr(incoming_request, provisioning_result_text(operation_outcome));
        provisioning_restart_soon();

        return ESP_OK;
    }

    httpd_resp_send_err(incoming_request,
                        (operation_outcome == PROVISIONING_INVALID_FORMAT) ? HTTPD_400_BAD_REQUEST
                                                                           : HTTPD_401_UNAUTHORIZED,
                        provisioning_result_text(operation_outcome));

    return ESP_FAIL;
}

void provisioning_start_http(void) {
    httpd_config_t settings = HTTPD_DEFAULT_CONFIG();
    httpd_uri_t uri_config = {
        .uri = "/config", .method = HTTP_POST, .handler = configuration_post_handler, .user_ctx = NULL};

    if (provisioning_web_server != NULL) {

        return;
    }

    if (httpd_start(&provisioning_web_server, &settings) == ESP_OK) {
        httpd_register_uri_handler(provisioning_web_server, &uri_config);
        ESP_LOGI(LOG_SOURCE,
                 "Portal HTTP de configuracion activo: POST /config (pide la contrasena de cuidador)");
    }
}
