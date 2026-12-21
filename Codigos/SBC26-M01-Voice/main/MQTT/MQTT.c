#include "MQTT.h"
#include "esp_event_base.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "cJSON.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "spiffs.h"
#include "WiFi.h"
#include "OTA.h"

#define TELEMETRY_TOPIC "v1/devices/me/telemetry"
#define ATTRIBUTE_TOPIC "v1/devices/me/attributes"
#define ATTRIBUTE_RESPONSE_TOPIC "v1/devices/me/attributes/response/"
#define ATTRIBUTE_REQUEST_TOPIC "v1/devices/me/attributes/request/1"
#define REMOTE_PROCEDURE_REQUEST_TOPIC "v1/devices/me/rpc/request/"
#define REMOTE_PROCEDURE_RESPONSE_TOPIC "v1/devices/me/rpc/response/"

#define WIFI_TELEMETRY_PERIOD_MILLISECONDS 60000

#define ATTRIBUTE_KEYS "{\"sharedKeys\":\"targetFwVer,targetFwUrl\"}"

static const char *LOG_SOURCE = "Thingsboard";

static esp_mqtt_client_handle_t messaging_client = NULL;
static bool is_connected = false;
static TaskHandle_t wifi_status_task_handle = NULL;

static void request_shared_attributes(void) {
    if (messaging_client != NULL && is_connected) {
        esp_mqtt_client_publish(messaging_client, ATTRIBUTE_REQUEST_TOPIC, ATTRIBUTE_KEYS, 0, 1, 0);
    }
}

static bool topic_starts_with(esp_mqtt_event_handle_t event, const char *prefix) {
    size_t length = strlen(prefix);

    return (event->topic_len >= length && strncmp(event->topic, prefix, length) == 0);
}

static void process_remote_call_request(esp_mqtt_event_handle_t event, const char *json_data) {
    char reply_topic[64];
    bool is_correct = false;
    int call_identifier = atoi(event->topic + strlen(REMOTE_PROCEDURE_REQUEST_TOPIC));

    cJSON *json_document = cJSON_Parse(json_data);
    if (json_document == NULL) {
        ESP_LOGE(LOG_SOURCE, "JSON de RPC no valido");

        return;
    }

    cJSON *method = cJSON_GetObjectItem(json_document, "method");

    if (cJSON_IsString(method)) {
        ESP_LOGI(LOG_SOURCE, "Comando RPC recibido: %s", method->valuestring);

        if (strcmp(method->valuestring, "actualizar") == 0 || strcmp(method->valuestring, "start_ota") == 0) {
            request_shared_attributes();
            is_correct = true;
        } else {
            ESP_LOGW(LOG_SOURCE, "Comando RPC desconocido");
        }
    }

    cJSON_Delete(json_document);

    snprintf(reply_topic, sizeof(reply_topic), REMOTE_PROCEDURE_RESPONSE_TOPIC "%d", call_identifier);
    esp_mqtt_client_publish(messaging_client, reply_topic, is_correct ? "{\"ok\":true}" : "{\"ok\":false}", 0,
                            1, 0);
}

static void mqtt_event_handler(void *event_handler_argument, esp_event_base_t base, int32_t event_id,
                               void *event_data) {
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    if (event_id == MQTT_EVENT_CONNECTED) {
        is_connected = true;
        ESP_LOGI(LOG_SOURCE, "Conectado a Thingsboard exitosamente");

        esp_mqtt_client_subscribe(messaging_client, ATTRIBUTE_TOPIC, 1);
        esp_mqtt_client_subscribe(messaging_client, ATTRIBUTE_RESPONSE_TOPIC "+", 1);
        esp_mqtt_client_subscribe(messaging_client, REMOTE_PROCEDURE_REQUEST_TOPIC "+", 1);

        request_shared_attributes();
        publish_device_attributes();
        publish_wireless_status();

    } else if (event_id == MQTT_EVENT_DISCONNECTED) {
        is_connected = false;
        ESP_LOGW(LOG_SOURCE, "Desconectado de Thingsboard");

    } else if (event_id == MQTT_EVENT_ERROR) {
        ESP_LOGE(LOG_SOURCE, "Error conectandonos a Thingsboard");

    } else if (event_id == MQTT_EVENT_DATA) {

        if (event->topic_len == 0 || event->data_len != event->total_data_len) {

            return;
        }

        char *json_data = malloc(event->data_len + 1);
        if (json_data == NULL) {

            return;
        }
        memcpy(json_data, event->data, event->data_len);
        json_data[event->data_len] = '\0';

        if (topic_starts_with(event, REMOTE_PROCEDURE_REQUEST_TOPIC)) {
            process_remote_call_request(event, json_data);
        } else if (topic_starts_with(event, ATTRIBUTE_TOPIC)) {
            process_firmware_shared_attributes(json_data);
        }

        free(json_data);
    }
}

static void wifi_status_telemetry_task(void *callback_argument) {
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(WIFI_TELEMETRY_PERIOD_MILLISECONDS));
        if (is_connected && !firmware_installation_in_progress) {
            publish_wireless_status();
        }
    }
}

void start_thingsboard(void) {

    if (wifi_status_task_handle == NULL) {
        xTaskCreate(wifi_status_telemetry_task, "wifi_tel_voz", 3072, NULL, 3, &wifi_status_task_handle);
    }

    if (messaging_client != NULL) {

        return;
    }

    char token[MAXIMUM_TOKEN_LENGTH];

    read_stored_configuration(NULL, NULL, token, NULL);

    if (token[0] == '\0') {
        ESP_LOGW(LOG_SOURCE, "No hay token de Thingsboard: introduzcalo por Bluetooth (PIN;TOKEN:xxxx)");

        return;
    }

    ESP_LOGI(LOG_SOURCE, "Iniciando thingsboard...");
    esp_mqtt_client_config_t messaging_configuration = {
        .broker.address.uri = CONFIG_THINGSBOARD_URI,
        .credentials.username = token,
    };

    messaging_client = esp_mqtt_client_init(&messaging_configuration);
    if (messaging_client == NULL) {
        ESP_LOGE(LOG_SOURCE, "Error al inicializar el cliente");

        return;
    }

    esp_mqtt_client_register_event(messaging_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(messaging_client);
}

static void publish_json(const char *topic, cJSON *json) {
    if (json == NULL) {
        ESP_LOGE(LOG_SOURCE, "Error al crear el objeto cJSON");

        return;
    }

    char *json_string = cJSON_PrintUnformatted(json);

    if (json_string != NULL) {
        if (messaging_client == NULL) {
            ESP_LOGW(LOG_SOURCE, "Sin cliente MQTT, no se envia: %s", json_string);
        } else {
            ESP_LOGI(LOG_SOURCE, "Enviando a %s: %s%s", topic, json_string,
                     is_connected ? "" : " (en cola, sin conexion)");

            if (esp_mqtt_client_publish(messaging_client, topic, json_string, 0, 1, 0) == -1) {
                ESP_LOGE(LOG_SOURCE, "Error al publicar en Thingsboard");
            }
        }
        cJSON_free(json_string);
    }

    cJSON_Delete(json);
}

static void append_wifi_fields(cJSON *json_value_object) {
    char connected_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = "Desconectado";
    int8_t connected_signal_strength = 0;
    wifi_get_connection_info(connected_network_name, sizeof(connected_network_name),
                             &connected_signal_strength);

    cJSON_AddStringToObject(json_value_object, "wifi_ssid", connected_network_name);
    cJSON_AddNumberToObject(json_value_object, "wifi_rssi", connected_signal_strength);
}

void publish_wireless_status(void) {
    cJSON *wireless_status_payload = cJSON_CreateObject();
    if (wireless_status_payload != NULL) {
        append_wifi_fields(wireless_status_payload);
    }
    publish_json(TELEMETRY_TOPIC, wireless_status_payload);
}

void publish_voice_telemetry(const char *voice_command, bool help_requested) {
    cJSON *voice_payload = cJSON_CreateObject();

    if (voice_payload != NULL) {
        char dispenser_command[24];
        if (help_requested) {
            snprintf(dispenser_command, sizeof(dispenser_command), "SOCORRO");
        } else {
            size_t i = 0;
            for (; voice_command[i] != '\0' && i < sizeof(dispenser_command) - 1; ++i) {
                dispenser_command[i] = (char)toupper((unsigned char)voice_command[i]);
            }
            dispenser_command[i] = '\0';
        }
        cJSON_AddStringToObject(voice_payload, "comando_voz", dispenser_command);
        cJSON_AddStringToObject(voice_payload, "evento", voice_command);
        cJSON_AddBoolToObject(voice_payload, "peticion_ayuda", help_requested);
        append_wifi_fields(voice_payload);
    }

    publish_json(TELEMETRY_TOPIC, voice_payload);
}

void publish_device_attributes(void) {
    cJSON *attributes_payload = cJSON_CreateObject();

    if (attributes_payload != NULL) {
        cJSON_AddStringToObject(attributes_payload, "tipo_nodo", "voz");
        cJSON_AddStringToObject(attributes_payload, "ordenes", "ayuda,recordatorio");
        cJSON_AddStringToObject(attributes_payload, "currentFwVer", FIRMWARE_VERSION);
    }

    publish_json(ATTRIBUTE_TOPIC, attributes_payload);
}
