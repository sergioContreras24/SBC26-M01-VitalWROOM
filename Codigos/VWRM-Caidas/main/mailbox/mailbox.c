#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"

#include "mailbox.h"

#include "text.h"

#define NODE_KEY_FILE "/spiffs/satkey.txt"
#define CAREGIVER_PIN_FILE "/spiffs/pin.txt"
#define BACKUP_ACCESS_POINT_FILE "/spiffs/ap.txt"

#define DISCOVERY_PORT 4210
#define DISCOVERY_ATTEMPTS 3
#define DISCOVERY_REQUEST "VWRM_BUZON?"
#define DISCOVERY_RESPONSE_PREFIX "VWRM_CENTRAL"
#define HTTP_TIMEOUT_MS 4000

#define NODE_KEY_MAXIMUM_SIZE 40
#define NODE_KEY_MINIMUM_LENGTH 8
#define PIN_BUFFER_SIZE 24
#define PIN_MINIMUM_LENGTH 4
#define PIN_MAXIMUM_LENGTH 16
#define ACCESS_POINT_SSID_BUFFER_SIZE 48
#define ACCESS_POINT_PASSWORD_BUFFER_SIZE 80
#define ACCESS_POINT_PASSWORD_MINIMUM_LENGTH 8
#define RESPONSE_BUFFER_SIZE 512
#define IP_TEXT_BUFFER_SIZE 20

static const char *TAG = "BUZON";

static bool read_first_line(const char *path, char *line, size_t line_size)
{
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        return false;
    }

    bool read_ok = (fgets(line, line_size, file) != NULL);
    fclose(file);

    if (read_ok) {
        line[strcspn(line, "\r\n")] = '\0';
    }

    return read_ok && line[0] != '\0';
}

static bool write_line(const char *path, const char *text)
{
    FILE *file = fopen(path, "w");

    if (file == NULL) {
        return false;
    }

    fprintf(file, "%s\n", text);
    fclose(file);

    return true;
}

static bool texts_are_equal(const char *first, const char *second)
{
    size_t first_length = strlen(first);
    size_t second_length = strlen(second);
    unsigned char difference = (first_length != second_length);

    for (size_t index = 0; index < first_length && index < second_length; index++) {
        difference |= (unsigned char)(first[index] ^ second[index]);
    }

    return difference == 0;
}

void mailbox_initialize(void)
{
    char pin[PIN_BUFFER_SIZE];

    if (read_first_line(CAREGIVER_PIN_FILE, pin, sizeof(pin))) {
        return;
    }

    text_copy(pin, sizeof(pin), CONFIG_INITIAL_CAREGIVER_PIN);

    if (write_line(CAREGIVER_PIN_FILE, pin)) {
        ESP_LOGW(TAG, "Primer arranque: PIN inicial del cuidador guardado (cambialo por Bluetooth con PIN;NEWPIN:nuevo)");
    } else {
        ESP_LOGE(TAG, "No se ha podido guardar el PIN del cuidador");
    }
}

bool mailbox_is_pin_correct(const char *pin)
{
    char stored_pin[PIN_BUFFER_SIZE];

    if (pin == NULL || !read_first_line(CAREGIVER_PIN_FILE, stored_pin, sizeof(stored_pin))) {
        return false;
    }

    return texts_are_equal(pin, stored_pin);
}

bool mailbox_set_pin(const char *new_pin)
{
    if (new_pin == NULL || strlen(new_pin) < PIN_MINIMUM_LENGTH || strlen(new_pin) > PIN_MAXIMUM_LENGTH ||
        strchr(new_pin, ';') != NULL) {
        return false;
    }

    return write_line(CAREGIVER_PIN_FILE, new_pin);
}

bool mailbox_set_node_key(const char *node_key)
{
    if (node_key == NULL || strlen(node_key) < NODE_KEY_MINIMUM_LENGTH || strlen(node_key) >= NODE_KEY_MAXIMUM_SIZE ||
        strpbrk(node_key, ";\r\n ") != NULL) {
        return false;
    }

    return write_line(NODE_KEY_FILE, node_key);
}

bool mailbox_has_node_key(void)
{
    char node_key[NODE_KEY_MAXIMUM_SIZE];

    return read_first_line(NODE_KEY_FILE, node_key, sizeof(node_key));
}

bool mailbox_set_backup_access_point(const char *ssid, const char *password)
{
    if (ssid == NULL || ssid[0] == '\0' || password == NULL || strlen(password) < ACCESS_POINT_PASSWORD_MINIMUM_LENGTH) {
        return false;
    }

    FILE *file = fopen(BACKUP_ACCESS_POINT_FILE, "w");

    if (file == NULL) {
        return false;
    }

    fprintf(file, "%s\n%s\n", ssid, password);
    fclose(file);

    return true;
}

bool mailbox_get_backup_access_point(char *ssid, size_t ssid_size, char *password, size_t password_size)
{
    char stored_ssid[ACCESS_POINT_SSID_BUFFER_SIZE] = {0};
    char stored_password[ACCESS_POINT_PASSWORD_BUFFER_SIZE] = {0};
    FILE *file = fopen(BACKUP_ACCESS_POINT_FILE, "r");

    text_copy(ssid, ssid_size, CONFIG_BACKUP_ACCESS_POINT_SSID);
    password[0] = '\0';

    if (file == NULL) {
        return false;
    }

    bool read_ok = (fgets(stored_ssid, sizeof(stored_ssid), file) != NULL) &&
                   (fgets(stored_password, sizeof(stored_password), file) != NULL);
    fclose(file);

    if (!read_ok) {
        return false;
    }

    stored_ssid[strcspn(stored_ssid, "\r\n")] = '\0';
    stored_password[strcspn(stored_password, "\r\n")] = '\0';

    if (stored_ssid[0] == '\0' || strlen(stored_password) < ACCESS_POINT_PASSWORD_MINIMUM_LENGTH) {
        return false;
    }

    text_copy(ssid, ssid_size, stored_ssid);
    text_copy(password, password_size, stored_password);

    return true;
}

static bool find_central(char *ip_text, size_t ip_text_size)
{
    struct sockaddr_in destination = {0};
    struct timeval receive_timeout = {.tv_sec = 1, .tv_usec = 0};
    int enable = 1;
    int udp_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    bool found = false;

    if (udp_socket >= 0) {
        setsockopt(udp_socket, SOL_SOCKET, SO_BROADCAST, &enable, sizeof(enable));
        setsockopt(udp_socket, SOL_SOCKET, SO_RCVTIMEO, &receive_timeout, sizeof(receive_timeout));

        destination.sin_family = AF_INET;
        destination.sin_port = htons(DISCOVERY_PORT);
        destination.sin_addr.s_addr = htonl(INADDR_BROADCAST);

        for (int attempt = 0; attempt < DISCOVERY_ATTEMPTS && !found; attempt++) {
            char response[24] = {0};
            struct sockaddr_in source;
            socklen_t source_length = sizeof(source);

            sendto(udp_socket, DISCOVERY_REQUEST, strlen(DISCOVERY_REQUEST), 0, (struct sockaddr *)&destination,
                   sizeof(destination));

            if (recvfrom(udp_socket, response, sizeof(response) - 1, 0, (struct sockaddr *)&source, &source_length) > 0 &&
                strncmp(response, DISCOVERY_RESPONSE_PREFIX, strlen(DISCOVERY_RESPONSE_PREFIX)) == 0) {
                inet_ntoa_r(source.sin_addr, ip_text, ip_text_size);
                found = true;
            }
        }

        close(udp_socket);
    }

    if (!found) {
        esp_netif_t *interface = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        esp_netif_ip_info_t ip_information;

        if (interface != NULL && esp_netif_get_ip_info(interface, &ip_information) == ESP_OK && ip_information.gw.addr != 0) {
            snprintf(ip_text, ip_text_size, IPSTR, IP2STR(&ip_information.gw));
            found = true;
        }
    }

    return found;
}

static int central_request(const char *ip_text, const char *path, esp_http_client_method_t method, const char *node_key,
                           char *body, size_t body_size)
{
    char url[128];
    int status_code = -1;

    snprintf(url, sizeof(url), "http://%s%s", ip_text, path);

    esp_http_client_config_t configuration = {
        .url = url,
        .method = method,
        .timeout_ms = HTTP_TIMEOUT_MS,
    };
    esp_http_client_handle_t client = esp_http_client_init(&configuration);

    if (client == NULL) {
        return -1;
    }

    esp_http_client_set_header(client, "X-Sat-Key", node_key);

    if (esp_http_client_open(client, 0) == ESP_OK) {
        esp_http_client_fetch_headers(client);
        status_code = esp_http_client_get_status_code(client);

        int bytes_read = esp_http_client_read_response(client, body, body_size - 1);
        body[(bytes_read > 0) ? bytes_read : 0] = '\0';
    }

    esp_http_client_cleanup(client);

    return status_code;
}

static mailbox_result_t apply_pending_credentials(cJSON *json, const char *ip_text, const char *node_identifier,
                                                  const char *node_key, char *response,
                                                  mailbox_store_credentials_callback_t store_credentials)
{
    cJSON *pending = (json != NULL) ? cJSON_GetObjectItem(json, "pending") : NULL;

    if (!cJSON_IsBool(pending) || !cJSON_IsTrue(pending)) {
        return MAILBOX_NO_CHANGES;
    }

    cJSON *ssid = cJSON_GetObjectItem(json, "ssid");
    cJSON *password = cJSON_GetObjectItem(json, "password");
    cJSON *token = cJSON_GetObjectItem(json, "token");

    if (!cJSON_IsString(ssid) || !cJSON_IsString(password)) {
        return MAILBOX_ERROR;
    }

    if (!store_credentials(ssid->valuestring, password->valuestring, cJSON_IsString(token) ? token->valuestring : "")) {
        return MAILBOX_ERROR;
    }

    char path[96];
    snprintf(path, sizeof(path), "/api/credentials/ack?nodo=%s", node_identifier);

    int status_code = central_request(ip_text, path, HTTP_METHOD_POST, node_key, response, RESPONSE_BUFFER_SIZE);
    ESP_LOGI(TAG, "Credenciales nuevas guardadas, ack HTTP %d", status_code);

    return (status_code == 200) ? MAILBOX_APPLIED : MAILBOX_ERROR;
}

mailbox_result_t mailbox_synchronize(const char *node_identifier, mailbox_store_credentials_callback_t store_credentials)
{
    char node_key[NODE_KEY_MAXIMUM_SIZE];
    char ip_text[IP_TEXT_BUFFER_SIZE];
    char path[96];
    mailbox_result_t result = MAILBOX_ERROR;

    if (!read_first_line(NODE_KEY_FILE, node_key, sizeof(node_key))) {
        return MAILBOX_NO_NODE_KEY;
    }

    if (!find_central(ip_text, sizeof(ip_text))) {
        return MAILBOX_CENTRAL_NOT_FOUND;
    }

    char *response = malloc(RESPONSE_BUFFER_SIZE);

    if (response == NULL) {
        return MAILBOX_ERROR;
    }

    snprintf(path, sizeof(path), "/api/credentials?nodo=%s", node_identifier);
    int status_code = central_request(ip_text, path, HTTP_METHOD_GET, node_key, response, RESPONSE_BUFFER_SIZE);

    if (status_code < 0) {
        result = MAILBOX_CENTRAL_NOT_FOUND;
    } else if (status_code == 200) {
        cJSON *json = cJSON_Parse(response);

        result = apply_pending_credentials(json, ip_text, node_identifier, node_key, response, store_credentials);
        cJSON_Delete(json);
    } else {
        ESP_LOGW(TAG, "El Central ha respondido HTTP %d", status_code);
    }

    free(response);

    return result;
}

const char *mailbox_result_to_text(mailbox_result_t result)
{
    switch (result) {
    case MAILBOX_NO_CHANGES:
        return "sin cambios";
    case MAILBOX_APPLIED:
        return "credenciales aplicadas";
    case MAILBOX_CENTRAL_NOT_FOUND:
        return "Central no encontrado";
    case MAILBOX_NO_NODE_KEY:
        return "falta la clave de nodos";
    default:
        return "error";
    }
}
