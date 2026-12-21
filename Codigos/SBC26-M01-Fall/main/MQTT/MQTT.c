#include "MQTT.h"
#include "OTA.h"
#include "fall_alerts.h"
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "sdkconfig.h"
#include "spiffs.h"
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TELEMETRY_TOPIC "v1/devices/me/telemetry"
#define ATTRIBUTE_TOPIC "v1/devices/me/attributes"
#define ATTRIBUTE_RESPONSE_TOPIC "v1/devices/me/attributes/response/"
#define ATTRIBUTE_REQUEST_TOPIC "v1/devices/me/attributes/request/1"
#define REMOTE_PROCEDURE_REQUEST_TOPIC "v1/devices/me/rpc/request/"
#define REMOTE_PROCEDURE_RESPONSE_TOPIC "v1/devices/me/rpc/response/"

#define RESPONSE_DEADLINE_MICROSECONDS (40LL * 1000 * 1000)

static const char *LOG_SOURCE = "Thingsboard";
static _Atomic(esp_mqtt_client_handle_t) messaging_client;
static atomic_bool is_connected;
static QueueHandle_t confirmations;

typedef struct {
    int msg_id;
    bool delivery_confirmed;
} publication_confirmation_t;

static void request_device_attributes(esp_mqtt_client_handle_t requested_session) {
    esp_mqtt_client_enqueue(requested_session, ATTRIBUTE_REQUEST_TOPIC,
                            "{\"sharedKeys\":\"targetFwVer,targetFwUrl\"}", 0, 1, 0, true);
}

static bool topic_has_prefix(esp_mqtt_event_handle_t reported_event, const char *prefix) {
    const size_t length = strlen(prefix);
    return reported_event->topic_len >= length && memcmp(reported_event->topic, prefix, length) == 0;
}

static void process_incoming_remote_call(esp_mqtt_event_handle_t reported_event, const char *json) {
    char topic[sizeof(REMOTE_PROCEDURE_RESPONSE_TOPIC) + 10];
    const int identifier_size = reported_event->topic_len - (sizeof(REMOTE_PROCEDURE_REQUEST_TOPIC) - 1);
    const char *id = reported_event->topic + sizeof(REMOTE_PROCEDURE_REQUEST_TOPIC) - 1;
    if (identifier_size < 1 || identifier_size > 10)
        return;
    for (int i = 0; i < identifier_size; ++i) {
        if (id[i] < '0' || id[i] > '9')
            return;
    }

    cJSON *json_document = cJSON_Parse(json);
    const cJSON *method = cJSON_GetObjectItemCaseSensitive(json_document, "method");
    const bool apply_update = cJSON_IsString(method) && strcmp(method->valuestring, "actualizar") == 0;
    cJSON_Delete(json_document);
    if (apply_update)
        request_device_attributes(reported_event->client);

    snprintf(topic, sizeof(topic), REMOTE_PROCEDURE_RESPONSE_TOPIC "%.*s", identifier_size, id);
    esp_mqtt_client_enqueue(reported_event->client, topic, apply_update ? "{\"ok\":true}" : "{\"ok\":false}",
                            0, 1, 0, true);
}

static void process_received_data(esp_mqtt_event_handle_t reported_event) {
    if (!reported_event->topic_len || reported_event->data_len != reported_event->total_data_len)
        return;
    char *json = malloc(reported_event->data_len + 1);
    if (!json)
        return;

    memcpy(json, reported_event->data, reported_event->data_len);
    json[reported_event->data_len] = '\0';
    if (topic_has_prefix(reported_event, REMOTE_PROCEDURE_REQUEST_TOPIC)) {
        process_incoming_remote_call(reported_event, json);
    } else if (topic_has_prefix(reported_event, ATTRIBUTE_TOPIC)) {
        const bool incomplete_firmware_update = process_firmware_shared_attributes(json);
        if (incomplete_firmware_update && !topic_has_prefix(reported_event, ATTRIBUTE_RESPONSE_TOPIC)) {
            request_device_attributes(reported_event->client);
        }
    }
    free(json);
}

static void mqtt_event_handler(void *callback_arguments, esp_event_base_t base, int32_t kind,
                               void *announcement_bytes) {
    esp_mqtt_event_handle_t reported_event = announcement_bytes;
    switch (kind) {
    case MQTT_EVENT_CONNECTED: {
        atomic_store(&is_connected, true);
        ESP_LOGI(LOG_SOURCE, "Conectado a ThingsBoard");

        esp_mqtt_client_subscribe(reported_event->client, ATTRIBUTE_TOPIC, 1);
        esp_mqtt_client_subscribe(reported_event->client, ATTRIBUTE_RESPONSE_TOPIC "+", 1);
        esp_mqtt_client_subscribe(reported_event->client, REMOTE_PROCEDURE_REQUEST_TOPIC "+", 1);
        request_device_attributes(reported_event->client);

        char attributes[80];
        snprintf(attributes, sizeof(attributes), "{\"currentFwVer\":\"%s\"}", installed_firmware_version());
        esp_mqtt_client_enqueue(reported_event->client, ATTRIBUTE_TOPIC, attributes, 0, 1, 0, true);
        break;
    }
    case MQTT_EVENT_DISCONNECTED:
        atomic_store(&is_connected, false);
        ESP_LOGW(LOG_SOURCE, "Desconectado de ThingsBoard");
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGW(LOG_SOURCE, "Error de conexion MQTT");
        break;
    case MQTT_EVENT_DATA:
        process_received_data(reported_event);
        break;
    case MQTT_EVENT_PUBLISHED:
    case MQTT_EVENT_DELETED: {
        const publication_confirmation_t confirmation = {
            .msg_id = reported_event->msg_id,
            .delivery_confirmed = kind == MQTT_EVENT_PUBLISHED,
        };
        xQueueSend(confirmations, &confirmation, 0);
        break;
    }
    default:
        break;
    }
}

static void send_pending_alerts(void *callback_argument) {
    esp_mqtt_client_handle_t requested_session = callback_argument;
    fall_alert_t pending_alert;
    int msg_id = 0;
    int64_t deadline_microseconds = 0;
    bool delivered = false;

    for (;;) {
        publication_confirmation_t confirmation;
        if (xQueueReceive(confirmations, &confirmation, pdMS_TO_TICKS(1000)) == pdTRUE && msg_id > 0 &&
            confirmation.msg_id == msg_id) {
            msg_id = 0;
            delivered = confirmation.delivery_confirmed;
        }
        if (delivered) {
            const esp_err_t error_result = acknowledge_alert(pending_alert.id);
            if (error_result != ESP_OK) {
                ESP_LOGW(LOG_SOURCE, "No se pudo retirar el aviso %" PRIu32 ": %s", pending_alert.id,
                         esp_err_to_name(error_result));
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
            ESP_LOGI(LOG_SOURCE, "ThingsBoard confirmo el aviso %" PRIu32, pending_alert.id);
            delivered = false;
        }
        if (msg_id > 0 && esp_timer_get_time() >= deadline_microseconds)
            msg_id = 0;
        if (msg_id <= 0 && atomic_load(&is_connected) && peek_first_alert(&pending_alert)) {
            char json[240];
            snprintf(json, sizeof(json),
                     "{\"evento\":\"caida_detectada\",\"caida_confirmada\":true,\"origen\":\"pulsera_c3\","
                     "\"id_evento\":%" PRIu32 ",\"pico_impacto_g\":%.2f,\"quietud_ms\":%" PRIu32 "}",
                     pending_alert.id, (double)pending_alert.operation_outcome.peak_impact_in_gravity_units,
                     pending_alert.operation_outcome.stillness_milliseconds);
            msg_id = esp_mqtt_client_enqueue(requested_session, TELEMETRY_TOPIC, json, 0, 1, 0, true);
            deadline_microseconds = esp_timer_get_time() + RESPONSE_DEADLINE_MICROSECONDS;
        }
    }
}

void start_thingsboard(void) {

    if (atomic_load(&messaging_client))
        return;

    char token[MAXIMUM_TOKEN_LENGTH];
    read_stored_configuration(NULL, NULL, token, NULL);
    if (!token[0]) {
        ESP_LOGW(LOG_SOURCE, "Introduce el token de ThingsBoard por Bluetooth (PIN;TOKEN:xxxx)");
        return;
    }

    confirmations = xQueueCreate(32, sizeof(publication_confirmation_t));
    if (!confirmations) {
        ESP_LOGE(LOG_SOURCE, "Sin memoria para confirmaciones MQTT");
        return;
    }
    const esp_mqtt_client_config_t config = {
        .broker.address.uri = CONFIG_THINGSBOARD_URI,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.username = token,
    };
    esp_mqtt_client_handle_t requested_session = esp_mqtt_client_init(&config);
    esp_err_t error_result =
        requested_session
            ? esp_mqtt_client_register_event(requested_session, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL)
            : ESP_ERR_NO_MEM;
    if (error_result == ESP_OK)
        error_result = esp_mqtt_client_start(requested_session);
    if (error_result == ESP_OK) {
        if (xTaskCreate(send_pending_alerts, "alertas_mqtt", 4096, requested_session, 4, NULL) == pdPASS) {
            atomic_store(&messaging_client, requested_session);
            return;
        }
        esp_mqtt_client_stop(requested_session);
        error_result = ESP_ERR_NO_MEM;
    }

    ESP_LOGE(LOG_SOURCE, "No se pudo iniciar MQTT: %s", esp_err_to_name(error_result));
    if (requested_session)
        esp_mqtt_client_destroy(requested_session);
    atomic_store(&is_connected, false);
    vQueueDelete(confirmations);
}

void publish_battery_telemetry(uint16_t millivolts, uint8_t calculated_percentage) {
    esp_mqtt_client_handle_t requested_session = atomic_load(&messaging_client);
    if (!requested_session || !atomic_load(&is_connected))
        return;

    char json[80];
    snprintf(json, sizeof(json), "{\"tension_bateria\":%.2f,\"bateria\":%u}", millivolts / 1000.0,
             (unsigned)calculated_percentage);
    esp_mqtt_client_enqueue(requested_session, TELEMETRY_TOPIC, json, 0, 0, 0, true);
}
