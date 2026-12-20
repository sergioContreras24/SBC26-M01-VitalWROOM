#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "sdkconfig.h"

#include "thingsboard.h"

#include "battery.h"
#include "ota.h"
#include "pill_dispenser.h"
#include "storage.h"

#define TOPIC_TELEMETRY "v1/devices/me/telemetry"
#define TOPIC_ATTRIBUTES "v1/devices/me/attributes"
#define TOPIC_ATTRIBUTES_RESPONSE "v1/devices/me/attributes/response/"
#define TOPIC_ATTRIBUTES_REQUEST "v1/devices/me/attributes/request/1"
#define TOPIC_RPC_REQUEST "v1/devices/me/rpc/request/"
#define TOPIC_RPC_RESPONSE "v1/devices/me/rpc/response/"

#define SHARED_ATTRIBUTE_KEYS "{\"sharedKeys\":\"horarios,hora_pastillero,dosis,targetFwVer,targetFwUrl\"}"

#define MQTT_QOS_AT_LEAST_ONCE 1
#define BATTERY_TASK_STACK_SIZE 4096
#define BATTERY_TASK_PRIORITY 3
#define BATTERY_FIRST_REPORT_DELAY_MS 5000

static const char *TAG = "Thingsboard";

static esp_mqtt_client_handle_t mqtt_client = NULL;
static bool mqtt_connected = false;

static void request_shared_attributes(void)
{
    if (mqtt_client != NULL && mqtt_connected) {
        esp_mqtt_client_publish(mqtt_client, TOPIC_ATTRIBUTES_REQUEST, SHARED_ATTRIBUTE_KEYS, 0, MQTT_QOS_AT_LEAST_ONCE, 0);
    }
}

static bool topic_starts_with(const esp_mqtt_event_handle_t event, const char *prefix)
{
    size_t prefix_length = strlen(prefix);

    return event->topic_len >= prefix_length && strncmp(event->topic, prefix, prefix_length) == 0;
}

static bool get_attribute_text(cJSON *object, const char *key, char *text, size_t text_size)
{
    cJSON *value = cJSON_GetObjectItem(object, key);

    if (cJSON_IsString(value)) {
        snprintf(text, text_size, "%s", value->valuestring);

        return true;
    }

    if (cJSON_IsNumber(value)) {
        snprintf(text, text_size, "%d", value->valueint);

        return true;
    }

    return false;
}

static void process_shared_attributes(const char *json_text)
{
    char schedule[SCHEDULE_TEXT_BUFFER_SIZE];
    char doses[DOSES_TEXT_BUFFER_SIZE];
    bool changed = false;

    cJSON *root = cJSON_Parse(json_text);

    if (root == NULL) {
        ESP_LOGE(TAG, "JSON de atributos no valido");

        return;
    }

    cJSON *attributes = cJSON_GetObjectItem(root, "shared");

    if (attributes == NULL) {
        attributes = root;
    }

    if (get_attribute_text(attributes, "horarios", schedule, sizeof(schedule)) ||
        get_attribute_text(attributes, "hora_pastillero", schedule, sizeof(schedule))) {
        ESP_LOGI(TAG, "Atributo recibido, horarios: %s", schedule);
        changed |= pill_dispenser_set_schedule(schedule);
    }

    if (get_attribute_text(attributes, "dosis", doses, sizeof(doses))) {
        ESP_LOGI(TAG, "Atributo recibido, dosis: %s", doses);
        changed |= pill_dispenser_set_doses(doses);
    }

    cJSON_Delete(root);

    if (changed) {
        thingsboard_send_attributes();
    }
}

static bool execute_rpc_method(const char *method, int value)
{
    if (strcmp(method, "dispensar") == 0) {
        if (value == 0) {
            value = 1;
        }

        return value >= 1 && value <= PILL_DISPENSER_MAXIMUM_DOSES_PER_INTAKE && pill_dispenser_request_dispense((uint8_t)value);
    }

    if (strcmp(method, "recargar") == 0) {
        if (value == 0) {
            value = CONFIG_TRAY_SECTIONS;
        }

        return value >= 1 && value <= CONFIG_TRAY_SECTIONS && pill_dispenser_request_refill((uint8_t)value);
    }

    if (strcmp(method, "confirmar") == 0) {
        return pill_dispenser_request_confirmation();
    }

    if (strcmp(method, "actualizar") == 0 || strcmp(method, "start_ota") == 0) {
        request_shared_attributes();

        return true;
    }

    ESP_LOGW(TAG, "Comando RPC desconocido");

    return false;
}

static void process_rpc_request(const esp_mqtt_event_handle_t event, const char *json_text)
{
    char response_topic[64];
    bool succeeded = false;
    int request_id = atoi(event->topic + strlen(TOPIC_RPC_REQUEST));

    cJSON *root = cJSON_Parse(json_text);

    if (root == NULL) {
        ESP_LOGE(TAG, "JSON de RPC no valido");

        return;
    }

    cJSON *method = cJSON_GetObjectItem(root, "method");
    cJSON *parameters = cJSON_GetObjectItem(root, "params");
    int value = cJSON_IsNumber(parameters) ? parameters->valueint : 0;

    if (cJSON_IsString(method)) {
        ESP_LOGI(TAG, "Comando RPC recibido: %s (%d)", method->valuestring, value);
        succeeded = execute_rpc_method(method->valuestring, value);
    }

    cJSON_Delete(root);

    snprintf(response_topic, sizeof(response_topic), TOPIC_RPC_RESPONSE "%d", request_id);
    esp_mqtt_client_publish(mqtt_client, response_topic, succeeded ? "{\"ok\":true,\"status\":\"ok\"}" : "{\"ok\":false}", 0,
                            MQTT_QOS_AT_LEAST_ONCE, 0);
}

static void process_data_event(const esp_mqtt_event_handle_t event)
{
    if (event->topic_len == 0 || event->data_len != event->total_data_len) {
        return;
    }

    char *json_text = malloc(event->data_len + 1);

    if (json_text == NULL) {
        return;
    }

    memcpy(json_text, event->data, event->data_len);
    json_text[event->data_len] = '\0';

    if (topic_starts_with(event, TOPIC_RPC_REQUEST)) {
        process_rpc_request(event, json_text);
    } else if (topic_starts_with(event, TOPIC_ATTRIBUTES)) {
        process_shared_attributes(json_text);
        ota_process_shared_attributes(json_text);
    }

    free(json_text);
}

static void mqtt_event_handler(void *handler_arguments, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch (event_id) {
    case MQTT_EVENT_CONNECTED:
        mqtt_connected = true;
        ESP_LOGI(TAG, "Conectado a Thingsboard exitosamente");

        esp_mqtt_client_subscribe(mqtt_client, TOPIC_ATTRIBUTES, MQTT_QOS_AT_LEAST_ONCE);
        esp_mqtt_client_subscribe(mqtt_client, TOPIC_ATTRIBUTES_RESPONSE "+", MQTT_QOS_AT_LEAST_ONCE);
        esp_mqtt_client_subscribe(mqtt_client, TOPIC_RPC_REQUEST "+", MQTT_QOS_AT_LEAST_ONCE);

        request_shared_attributes();
        thingsboard_send_attributes();
        break;

    case MQTT_EVENT_DISCONNECTED:
        mqtt_connected = false;
        ESP_LOGW(TAG, "Desconectado de Thingsboard");
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "Error conectandonos a Thingsboard");
        break;

    case MQTT_EVENT_DATA:
        process_data_event(event);
        break;

    default:
        break;
    }
}

static void battery_report_task(void *argument)
{
    vTaskDelay(pdMS_TO_TICKS(BATTERY_FIRST_REPORT_DELAY_MS));

    while (1) {
        if (mqtt_connected) {
            thingsboard_send_battery();
        }

        vTaskDelay(pdMS_TO_TICKS((uint32_t)CONFIG_BATTERY_REPORT_INTERVAL_MIN * 60 * 1000));
    }
}

void thingsboard_start(void)
{
    if (mqtt_client != NULL) {
        return;
    }

    static char token[TOKEN_BUFFER_SIZE];

    token[0] = '\0';
    storage_read_credentials(NULL, NULL, token);

    if (token[0] == '\0') {
        ESP_LOGW(TAG, "No hay token de Thingsboard guardado: se espera a recibirlo por Bluetooth o por el Central");

        return;
    }

    ESP_LOGI(TAG, "Iniciando thingsboard...");

    esp_mqtt_client_config_t configuration = {
        .broker.address.uri = CONFIG_THINGSBOARD_URI,
        .credentials.username = token,
    };

    mqtt_client = esp_mqtt_client_init(&configuration);

    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "Error al inicializar el cliente");

        return;
    }

    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt_client);

    xTaskCreate(battery_report_task, "battery_report", BATTERY_TASK_STACK_SIZE, NULL, BATTERY_TASK_PRIORITY, NULL);
}

static void add_wifi_information(cJSON *json)
{
    wifi_ap_record_t access_point;

    if (esp_wifi_sta_get_ap_info(&access_point) == ESP_OK) {
        cJSON_AddStringToObject(json, "wifi_ssid", (const char *)access_point.ssid);
        cJSON_AddNumberToObject(json, "rssi", access_point.rssi);
    } else {
        cJSON_AddStringToObject(json, "wifi_ssid", "Desconectado");
        cJSON_AddNumberToObject(json, "rssi", 0);
    }
}

static void publish_json(const char *topic, cJSON *json)
{
    if (json == NULL) {
        ESP_LOGE(TAG, "Error al crear el objeto cJSON");

        return;
    }

    char *json_text = cJSON_PrintUnformatted(json);

    if (json_text != NULL) {
        if (mqtt_client == NULL) {
            ESP_LOGW(TAG, "Sin cliente MQTT, no se envia: %s", json_text);
        } else {
            ESP_LOGI(TAG, "Enviando a %s: %s%s", topic, json_text, mqtt_connected ? "" : " (en cola, sin conexion)");

            if (esp_mqtt_client_publish(mqtt_client, topic, json_text, 0, MQTT_QOS_AT_LEAST_ONCE, 0) == -1) {
                ESP_LOGE(TAG, "Error al publicar en Thingsboard");
            }
        }

        cJSON_free(json_text);
    }

    cJSON_Delete(json);
}

static const char *event_to_card_state(const char *event)
{
    if (strncmp(event, "dispensado", strlen("dispensado")) == 0) {
        return "Pendiente";
    }

    if (strcmp(event, "toma_confirmada") == 0) {
        return "Tomado";
    }

    if (strcmp(event, "toma_no_confirmada") == 0 || strcmp(event, "recordatorio_toma") == 0) {
        return "No tomado";
    }

    if (strcmp(event, "alarma_toma") == 0) {
        return "Alarma";
    }

    if (strcmp(event, "pastillero_vacio") == 0) {
        return "Vacio";
    }

    return "Listo";
}

void thingsboard_send_event(const char *event, uint8_t doses, uint8_t remaining_doses, bool alert)
{
    cJSON *json = cJSON_CreateObject();

    if (json != NULL) {
        cJSON_AddStringToObject(json, "evento", event);
        cJSON_AddStringToObject(json, "pastillero", event_to_card_state(event));
        cJSON_AddNumberToObject(json, "dosis", doses);
        cJSON_AddNumberToObject(json, "dosis_restantes", remaining_doses);
        cJSON_AddBoolToObject(json, "alerta_toma", alert);
        add_wifi_information(json);
    }

    publish_json(TOPIC_TELEMETRY, json);
}

void thingsboard_send_attributes(void)
{
    char schedule[SCHEDULE_TEXT_BUFFER_SIZE];
    char doses[DOSES_TEXT_BUFFER_SIZE];
    uint8_t remaining_doses;

    pill_dispenser_get_configuration(schedule, sizeof(schedule), doses, sizeof(doses), &remaining_doses);

    cJSON *json = cJSON_CreateObject();

    if (json != NULL) {
        cJSON_AddStringToObject(json, "horarios_activos", schedule);
        cJSON_AddStringToObject(json, "dosis_activas", doses);
        cJSON_AddNumberToObject(json, "dosis_restantes", remaining_doses);
        cJSON_AddStringToObject(json, "currentFwVer", FIRMWARE_VERSION);
    }

    publish_json(TOPIC_ATTRIBUTES, json);
}

void thingsboard_send_battery(void)
{
    battery_reading_t reading = battery_read();
    cJSON *json = cJSON_CreateObject();

    if (json != NULL) {
        if (reading.valid) {
            cJSON_AddNumberToObject(json, "bateria_pastillero", reading.percentage);
            cJSON_AddNumberToObject(json, "bateria_mv_pastillero", reading.battery_millivolts);
        }

        cJSON_AddStringToObject(json, "pastillero_fw", FIRMWARE_VERSION);
        add_wifi_information(json);
    }

    publish_json(TOPIC_TELEMETRY, json);
}
