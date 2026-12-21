#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "sdkconfig.h"

#include "thingsboard.h"

#include "battery.h"
#include "ble.h"
#include "clock.h"
#include "door.h"
#include "night_schedule.h"
#include "ota.h"
#include "storage.h"

#define TOPIC_TELEMETRY "v1/devices/me/telemetry"
#define TOPIC_ATTRIBUTES "v1/devices/me/attributes"
#define TOPIC_ATTRIBUTES_REQUEST_INITIAL TOPIC_ATTRIBUTES "/request/1"
#define TOPIC_ATTRIBUTES_REQUEST_FIRMWARE TOPIC_ATTRIBUTES "/request/2"
#define TOPIC_ATTRIBUTES_RESPONSE_PREFIX TOPIC_ATTRIBUTES "/response/"
#define TOPIC_ATTRIBUTES_RESPONSE_INITIAL TOPIC_ATTRIBUTES_RESPONSE_PREFIX "1"
#define TOPIC_RPC_REQUEST_PREFIX "v1/devices/me/rpc/request/"
#define TOPIC_RPC_RESPONSE_PREFIX "v1/devices/me/rpc/response/"

#define NO_SCHEDULE_CONFIRMATION (-1)
#define SCHEDULE_CONFIRMATION_SENDING (-2)

#define ATTRIBUTES_WAIT_MS 10000
#define OTA_WAIT_MAXIMUM_MS 600000
#define MONITOR_TASK_STACK_SIZE 4096
#define MONITOR_TASK_PRIORITY 5
#define DOOR_SETTLE_DELAY_MS 2500
#define DOOR_POLL_MS 500
#define CLOSING_NOTIFICATION_DELAY_MS 1500
#define BLUETOOTH_POLL_MS 1000
#define WAIT_POLL_MS 200
#define MICROSECONDS_PER_MILLISECOND 1000
#define MAXIMUM_RPC_RESPONSE_TOPIC_LENGTH 64
#define APPLIED_SCHEDULE_PAYLOAD_SIZE 192
#define FIRMWARE_PAYLOAD_SIZE 64
#define TIME_TEXT_SIZE 16

static const char *TAG = "TB_PUERTA";

static esp_mqtt_client_handle_t mqtt_client = NULL;
static bool broker_connected = false;

static portMUX_TYPE attributes_lock = portMUX_INITIALIZER_UNLOCKED;
static bool attributes_received = false;
static int schedule_confirmation_id = NO_SCHEDULE_CONFIRMATION;

static struct {
    char *data;
    int length;
    int received;
    bool initial_response;
} shared_message;

static void send_telemetry(bool door_open)
{
    cJSON *json = cJSON_CreateObject();

    if (json == NULL) {
        return;
    }

    char current_time[TIME_TEXT_SIZE];
    clock_format_current_time(current_time, sizeof(current_time));

    battery_reading_t battery = battery_read();

    cJSON_AddStringToObject(json, "hora_actual", current_time);
    cJSON_AddStringToObject(json, "puerta", door_open ? "Abierta" : "Cerrada");
    cJSON_AddBoolToObject(json, "horario_nocturno", night_schedule_is_night_time());
    cJSON_AddNumberToObject(json, "bateria_puerta", battery.percentage);
    cJSON_AddNumberToObject(json, "bateria_pin_mv_puerta", battery.pin_millivolts);
    cJSON_AddNumberToObject(json, "bateria_estado_puerta", battery.status);

    wifi_ap_record_t access_point;

    if (esp_wifi_sta_get_ap_info(&access_point) == ESP_OK) {
        cJSON_AddStringToObject(json, "wifi_ssid_puerta", (const char *)access_point.ssid);
        cJSON_AddNumberToObject(json, "wifi_rssi_puerta", access_point.rssi);
    } else {
        cJSON_AddStringToObject(json, "wifi_ssid_puerta", "Desconectado");
        cJSON_AddNumberToObject(json, "wifi_rssi_puerta", 0);
    }

    char *payload = cJSON_PrintUnformatted(json);

    if (payload != NULL) {
        ESP_LOGI(TAG, "Publicando telemetria: %s", payload);
        esp_mqtt_client_publish(mqtt_client, TOPIC_TELEMETRY, payload, 0, 1, 0);
        cJSON_free(payload);
    }

    cJSON_Delete(json);
}

static void request_firmware_attributes(void)
{
    if (broker_connected) {
        esp_mqtt_client_publish(mqtt_client, TOPIC_ATTRIBUTES_REQUEST_FIRMWARE,
                                "{\"sharedKeys\":\"targetFwUrl_puerta,targetFwVer_puerta\"}", 0, 1, 0);
    }
}

static void wait_before_sleeping(void)
{
    int64_t wait_started_us = esp_timer_get_time();
    int64_t update_started_us = 0;

    while (true) {
        portENTER_CRITICAL(&attributes_lock);
        bool initial_attributes_processed = attributes_received;
        bool schedule_confirmation_pending = schedule_confirmation_id != NO_SCHEDULE_CONFIRMATION;
        portEXIT_CRITICAL(&attributes_lock);

        if (ota_is_in_progress()) {
            if (update_started_us == 0) {
                update_started_us = esp_timer_get_time();
                ESP_LOGI(TAG, "OTA en curso: se espera a que termine antes de dormir...");
            }

            if ((esp_timer_get_time() - update_started_us) / MICROSECONDS_PER_MILLISECOND > OTA_WAIT_MAXIMUM_MS) {
                ESP_LOGW(TAG, "La OTA tarda demasiado; se deja de esperar.");
                break;
            }
        } else if (initial_attributes_processed && !schedule_confirmation_pending) {
            break;
        } else if ((esp_timer_get_time() - wait_started_us) / MICROSECONDS_PER_MILLISECOND > ATTRIBUTES_WAIT_MS) {
            if (initial_attributes_processed) {
                ESP_LOGW(TAG, "No se recibio el acuse MQTT del horario aplicado.");
            } else {
                ESP_LOGW(TAG, "No han llegado los atributos; se duerme sin comprobar OTA.");
            }
            break;
        }

        vTaskDelay(pdMS_TO_TICKS(WAIT_POLL_MS));
    }
}

static void monitor_door_and_sleep_task(void *argument)
{
    vTaskDelay(pdMS_TO_TICKS(DOOR_SETTLE_DELAY_MS));

    if (door_is_open()) {
        ESP_LOGI(TAG, "Puerta abierta. Esperando cierre para notificar y dormir...");

        while (door_is_open()) {
            vTaskDelay(pdMS_TO_TICKS(DOOR_POLL_MS));
        }

        ESP_LOGI(TAG, "Puerta CERRADA. Notificando cierre a ThingsBoard...");
        send_telemetry(false);

        vTaskDelay(pdMS_TO_TICKS(CLOSING_NOTIFICATION_DELAY_MS));
    }

    while (ble_is_phone_connected()) {
        vTaskDelay(pdMS_TO_TICKS(BLUETOOTH_POLL_MS));
    }

    wait_before_sleeping();

    if (!ota_is_in_progress()) {
        esp_mqtt_client_stop(mqtt_client);
        door_enter_deep_sleep();
    }

    vTaskDelete(NULL);
}

static int read_night_time(const cJSON *attributes, const char *key)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(attributes, key);

    if (item == NULL) {
        return NIGHT_TIME_UNCHANGED;
    }

    int minutes = NIGHT_TIME_UNCHANGED;

    if (cJSON_IsString(item)) {
        minutes = night_schedule_parse_time(item->valuestring);
    } else if (cJSON_IsNumber(item) && item->valuedouble == item->valueint) {
        char hour_text[NIGHT_TIME_TEXT_SIZE];

        snprintf(hour_text, sizeof(hour_text), "%d", item->valueint);
        minutes = night_schedule_parse_time(hour_text);
    }

    if (minutes == NIGHT_TIME_UNCHANGED) {
        ESP_LOGW(TAG, "Se conserva %s: se esperaba una hora con formato HH:MM.", key);
    }

    return minutes;
}

#define NIGHT_ONLY_UNCHANGED (-1)

static int read_night_only(const cJSON *attributes)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(attributes, "solo_vigilar_noche");

    if (cJSON_IsBool(item)) {
        return cJSON_IsTrue(item) ? 1 : 0;
    }

    if (item != NULL) {
        ESP_LOGW(TAG, "Se conserva solo_vigilar_noche: se esperaba true o false.");
    }

    return NIGHT_ONLY_UNCHANGED;
}

static void publish_applied_schedule(night_schedule_t schedule)
{
    char payload[APPLIED_SCHEDULE_PAYLOAD_SIZE];

    char start_text[NIGHT_TIME_TEXT_SIZE];
    char end_text[NIGHT_TIME_TEXT_SIZE];

    night_schedule_format_time(schedule.start_minute, start_text, sizeof(start_text));
    night_schedule_format_time(schedule.end_minute, end_text, sizeof(end_text));

    snprintf(payload, sizeof(payload),
             "{\"hora_inicio_nocturno_aplicada\":\"%s\",\"hora_fin_nocturno_aplicada\":\"%s\","
             "\"solo_vigilar_noche_aplicada\":%s}",
             start_text, end_text, night_schedule_is_night_only() ? "true" : "false");

    portENTER_CRITICAL(&attributes_lock);
    schedule_confirmation_id = SCHEDULE_CONFIRMATION_SENDING;
    portEXIT_CRITICAL(&attributes_lock);

    int message_id = esp_mqtt_client_publish(mqtt_client, TOPIC_ATTRIBUTES, payload, 0, 1, 0);

    portENTER_CRITICAL(&attributes_lock);
    schedule_confirmation_id = (message_id > 0) ? message_id : NO_SCHEDULE_CONFIRMATION;
    portEXIT_CRITICAL(&attributes_lock);

    if (message_id < 0) {
        ESP_LOGW(TAG, "No se pudo publicar el horario aplicado (%d).", message_id);
    }
}

static void process_shared_attributes(const char *json_text, bool initial_response)
{
    cJSON *root = cJSON_ParseWithOpts(json_text, NULL, true);

    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);

        return;
    }

    const cJSON *shared_attributes = cJSON_GetObjectItemCaseSensitive(root, "shared");

    if (shared_attributes == NULL) {
        shared_attributes = root;
    }

    if (cJSON_IsObject(shared_attributes)) {
        int start_minute = read_night_time(shared_attributes, "hora_inicio_nocturno");
        int end_minute = read_night_time(shared_attributes, "hora_fin_nocturno");

        int night_only = read_night_only(shared_attributes);

        if (night_only != NIGHT_ONLY_UNCHANGED) {
            night_schedule_set_night_only(night_only == 1);
        }

        if (initial_response || start_minute != NIGHT_TIME_UNCHANGED || end_minute != NIGHT_TIME_UNCHANGED ||
            night_only != NIGHT_ONLY_UNCHANGED) {
            publish_applied_schedule(night_schedule_apply(start_minute, end_minute));
        }
    }

    cJSON_Delete(root);

    ota_process_shared_attributes(json_text);

    if (initial_response) {
        portENTER_CRITICAL(&attributes_lock);
        attributes_received = true;
        portEXIT_CRITICAL(&attributes_lock);
    }
}

static void clear_shared_message(void)
{
    free(shared_message.data);
    shared_message.data = NULL;
}

static bool topic_equals(const esp_mqtt_event_handle_t event, const char *topic)
{
    size_t length = strlen(topic);

    return (size_t)event->topic_len == length && memcmp(event->topic, topic, length) == 0;
}

static bool topic_starts_with(const esp_mqtt_event_handle_t event, const char *prefix)
{
    size_t length = strlen(prefix);

    return (size_t)event->topic_len > length && memcmp(event->topic, prefix, length) == 0;
}

static void receive_shared_attributes(esp_mqtt_event_handle_t event)
{
    if (event->current_data_offset == 0 && event->topic != NULL) {
        clear_shared_message();

        if (event->topic_len <= 0 || event->total_data_len <= 0) {
            return;
        }

        if (!topic_equals(event, TOPIC_ATTRIBUTES) && !topic_starts_with(event, TOPIC_ATTRIBUTES_RESPONSE_PREFIX)) {
            return;
        }

        shared_message.data = malloc((size_t)event->total_data_len + 1);

        if (shared_message.data == NULL) {
            ESP_LOGW(TAG, "Sin memoria para recibir los atributos compartidos.");

            return;
        }

        shared_message.length = event->total_data_len;
        shared_message.received = 0;
        shared_message.initial_response = topic_equals(event, TOPIC_ATTRIBUTES_RESPONSE_INITIAL);
    }

    if (shared_message.data == NULL) {
        return;
    }

    if (event->current_data_offset != shared_message.received || event->data_len < 0 ||
        event->data_len > shared_message.length - shared_message.received || (event->data_len > 0 && event->data == NULL)) {
        clear_shared_message();

        return;
    }

    if (event->data_len > 0) {
        memcpy(shared_message.data + shared_message.received, event->data, event->data_len);
        shared_message.received += event->data_len;
    }

    if (shared_message.received == shared_message.length) {
        shared_message.data[shared_message.length] = '\0';
        process_shared_attributes(shared_message.data, shared_message.initial_response);
        clear_shared_message();
    }
}

static void handle_rpc_request(esp_mqtt_event_handle_t event)
{
    char *request_text = malloc(event->data_len + 1);

    if (request_text == NULL) {
        return;
    }

    memcpy(request_text, event->data, event->data_len);
    request_text[event->data_len] = '\0';

    cJSON *root = cJSON_Parse(request_text);
    cJSON *method = (root != NULL) ? cJSON_GetObjectItem(root, "method") : NULL;

    if (cJSON_IsString(method) && strcmp(method->valuestring, "start_ota") == 0) {
        char response_topic[MAXIMUM_RPC_RESPONSE_TOPIC_LENGTH] = TOPIC_RPC_RESPONSE_PREFIX;
        size_t prefix_length = strlen(response_topic);
        size_t identifier_length = (size_t)event->topic_len - strlen(TOPIC_RPC_REQUEST_PREFIX);

        if (identifier_length > 0 && identifier_length < sizeof(response_topic) - prefix_length) {
            memcpy(response_topic + prefix_length, event->topic + strlen(TOPIC_RPC_REQUEST_PREFIX), identifier_length);
            response_topic[prefix_length + identifier_length] = '\0';
            esp_mqtt_client_publish(mqtt_client, response_topic, "{\"status\":\"ota_requested\"}", 0, 1, 0);
        }

        request_firmware_attributes();
    }

    cJSON_Delete(root);
    free(request_text);
}

static void on_connected(void)
{
    broker_connected = true;

    portENTER_CRITICAL(&attributes_lock);
    attributes_received = false;
    schedule_confirmation_id = NO_SCHEDULE_CONFIRMATION;
    portEXIT_CRITICAL(&attributes_lock);

    esp_mqtt_client_subscribe(mqtt_client, TOPIC_ATTRIBUTES, 1);
    esp_mqtt_client_subscribe(mqtt_client, TOPIC_ATTRIBUTES_RESPONSE_PREFIX "+", 1);
    esp_mqtt_client_subscribe(mqtt_client, TOPIC_RPC_REQUEST_PREFIX "+", 1);

    esp_mqtt_client_publish(
        mqtt_client, TOPIC_ATTRIBUTES_REQUEST_INITIAL,
        "{\"sharedKeys\":\"hora_inicio_nocturno,hora_fin_nocturno,solo_vigilar_noche,targetFwUrl_puerta,targetFwVer_puerta\"}", 0,
        1, 0);

    char firmware_payload[FIRMWARE_PAYLOAD_SIZE];

    snprintf(firmware_payload, sizeof(firmware_payload), "{\"currentFwVer_puerta\":\"%s\"}", FIRMWARE_VERSION);
    esp_mqtt_client_publish(mqtt_client, TOPIC_ATTRIBUTES, firmware_payload, 0, 1, 0);

    send_telemetry(door_is_open());
}

static void on_published(esp_mqtt_event_handle_t event)
{
    static bool monitor_task_started = false;

    portENTER_CRITICAL(&attributes_lock);
    if (event->msg_id == schedule_confirmation_id) {
        schedule_confirmation_id = NO_SCHEDULE_CONFIRMATION;
    }
    portEXIT_CRITICAL(&attributes_lock);

    if (!monitor_task_started) {
        monitor_task_started = true;
        xTaskCreate(monitor_door_and_sleep_task, "monitor_door", MONITOR_TASK_STACK_SIZE, NULL, MONITOR_TASK_PRIORITY, NULL);
    }
}

static void mqtt_event_handler(void *handler_arguments, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch (event_id) {
    case MQTT_EVENT_CONNECTED:
        on_connected();
        break;

    case MQTT_EVENT_PUBLISHED:
        on_published(event);
        break;

    case MQTT_EVENT_DATA:
        if (event->topic != NULL && topic_starts_with(event, TOPIC_RPC_REQUEST_PREFIX)) {
            handle_rpc_request(event);
        } else {
            receive_shared_attributes(event);
        }
        break;

    case MQTT_EVENT_DISCONNECTED:
        clear_shared_message();
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "Error en la comunicacion MQTT");
        door_enter_deep_sleep();
        break;

    default:
        break;
    }
}

void thingsboard_start(void)
{
    char device_token[TOKEN_BUFFER_SIZE];

    storage_read_credentials(NULL, NULL, device_token);

    esp_mqtt_client_config_t configuration = {
        .broker.address.uri = CONFIG_THINGSBOARD_URI,
        .credentials.username = device_token,
    };

    mqtt_client = esp_mqtt_client_init(&configuration);
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt_client);
}
