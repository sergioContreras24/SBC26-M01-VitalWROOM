#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/time.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_crt_bundle.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "mqtt_client.h"
#include "cJSON.h"
#include "spiffs.h"
#include "iaq_core.h"
#include "OTA.h"
#include "OLED.h"
#include "wifi.h"
#include "mqtt.h"

#define TELEMETRY_INTERVAL_MILLISECONDS 15000
#define OFFLINE_QUEUE_CAPACITY 100
#define MINIMUM_HEAP_RESERVE_BYTES 35000

typedef struct {
    char source_name[20];
    int64_t timestamp_milliseconds;
    char values_json[320];
} offline_telemetry_record_t;

static const char *LOG_SOURCE = "THINGSBOARD_CENTRAL";

static esp_mqtt_client_handle_t broker_client = NULL;
static bool broker_connected = false;
static TaskHandle_t telemetry_task_handle = NULL;
static SemaphoreHandle_t telemetry_data_mutex = NULL;

static float latest_temperature_celsius = 22.0f;
static float latest_humidity_percentage = 50.0f;
static float latest_carbon_dioxide_percentage = 0.0f;
static float latest_organic_compounds_percentage = 0.0f;
static uint8_t latest_light_percentage = 50;
static char latest_power_source[24] = "RED_ELECTRICA";
static float latest_battery_voltage = 3.60f;
static uint8_t latest_battery_percentage = 60;

static environmental_thresholds_t current_thresholds = {.minimum_warning_temperature = 20.0f,
                                                        .minimum_critical_temperature = 18.0f,
                                                        .maximum_warning_temperature = 25.0f,
                                                        .maximum_critical_temperature = 27.0f,

                                                        .minimum_warning_humidity = 35.0f,
                                                        .minimum_critical_humidity = 30.0f,
                                                        .maximum_warning_humidity = 65.0f,
                                                        .maximum_critical_humidity = 75.0f,

                                                        .maximum_warning_carbon_dioxide_percentage = 22.6f,
                                                        .maximum_critical_carbon_dioxide_percentage = 48.4f,

                                                        .maximum_warning_organic_compounds_percentage = 30.0f,
                                                        .maximum_critical_organic_compounds_percentage =
                                                            60.0f};

static offline_telemetry_record_t offline_queue[OFFLINE_QUEUE_CAPACITY];
static size_t offline_queue_head = 0;
static size_t offline_queue_tail = 0;
static size_t offline_queue_count = 0;

static void ensure_telemetry_data_mutex(void) {
    if (telemetry_data_mutex == NULL) {
        telemetry_data_mutex = xSemaphoreCreateMutex();
    }
}

static int64_t get_current_epoch_milliseconds(void) {
    struct timeval clock_time;
    gettimeofday(&clock_time, NULL);
    return ((int64_t)clock_time.tv_sec * 1000LL) + ((int64_t)clock_time.tv_usec / 1000LL);
}

static void enqueue_offline_record_locked(const char *source_name, const char *values_json,
                                          int64_t timestamp_milliseconds) {
    if ((esp_get_free_heap_size() < MINIMUM_HEAP_RESERVE_BYTES && offline_queue_count > 0) ||
        offline_queue_count >= OFFLINE_QUEUE_CAPACITY) {
        offline_queue_head = (offline_queue_head + 1) % OFFLINE_QUEUE_CAPACITY;
        offline_queue_count--;
    }

    offline_telemetry_record_t *slot = &offline_queue[offline_queue_tail];
    strncpy(slot->source_name, source_name, sizeof(slot->source_name) - 1);
    slot->source_name[sizeof(slot->source_name) - 1] = '\0';
    slot->timestamp_milliseconds = timestamp_milliseconds;
    strncpy(slot->values_json, values_json, sizeof(slot->values_json) - 1);
    slot->values_json[sizeof(slot->values_json) - 1] = '\0';

    offline_queue_tail = (offline_queue_tail + 1) % OFFLINE_QUEUE_CAPACITY;
    offline_queue_count++;

    ESP_LOGI(LOG_SOURCE, "Telemetria guardada offline [%s] (cola: %u/%u)", slot->source_name,
             (unsigned)offline_queue_count, (unsigned)OFFLINE_QUEUE_CAPACITY);
}

static bool publish_json_with_timestamp(const char *values_json, int64_t timestamp_milliseconds) {
    if (!broker_connected || broker_client == NULL) {
        return false;
    }

    cJSON *values_object = cJSON_Parse(values_json);
    if (values_object == NULL) {
        return false;
    }

    cJSON *envelope = cJSON_CreateObject();
    if (envelope == NULL) {
        cJSON_Delete(values_object);
        return false;
    }

    if (timestamp_milliseconds > 1700000000000LL) {
        cJSON_AddNumberToObject(envelope, "ts", (double)timestamp_milliseconds);
        cJSON_AddItemToObject(envelope, "values", values_object);
    } else {
        cJSON_Delete(envelope);
        envelope = values_object;
    }

    char *payload = cJSON_PrintUnformatted(envelope);
    cJSON_Delete(envelope);

    if (payload == NULL) {
        return false;
    }

    ESP_LOGI(LOG_SOURCE, "Publicando a ThingsBoard: %s", payload);
    int msg_id = esp_mqtt_client_publish(broker_client, "v1/devices/me/telemetry", payload, 0, 1, 0);
    cJSON_free(payload);

    return (msg_id >= 0);
}

static void flush_offline_queue(void) {
    while (broker_connected && !firmware_update_in_progress) {
        offline_telemetry_record_t record;

        ensure_telemetry_data_mutex();
        xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);
        if (offline_queue_count == 0) {
            xSemaphoreGive(telemetry_data_mutex);
            break;
        }
        record = offline_queue[offline_queue_head];
        offline_queue_head = (offline_queue_head + 1) % OFFLINE_QUEUE_CAPACITY;
        offline_queue_count--;
        xSemaphoreGive(telemetry_data_mutex);

        if (!publish_json_with_timestamp(record.values_json, record.timestamp_milliseconds)) {
            xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);
            enqueue_offline_record_locked(record.source_name, record.values_json,
                                          record.timestamp_milliseconds);
            xSemaphoreGive(telemetry_data_mutex);
            break;
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void build_central_values_json(char *result_buffer, size_t buffer_capacity) {
    ensure_telemetry_data_mutex();
    xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);

    cJSON *json_root = cJSON_CreateObject();
    double rounded_temperature =
        ((int)(latest_temperature_celsius * 10.0f + (latest_temperature_celsius >= 0 ? 0.5f : -0.5f))) / 10.0;
    double rounded_humidity = ((int)(latest_humidity_percentage * 10.0f + 0.5f)) / 10.0;
    double rounded_carbon_dioxide_percentage =
        ((int)(latest_carbon_dioxide_percentage * 10.0f + 0.5f)) / 10.0;
    double rounded_organic_compounds_percentage =
        ((int)(latest_organic_compounds_percentage * 10.0f + 0.5f)) / 10.0;

    char connected_network_name[33] = "Desconectado";
    int8_t connected_signal_strength = 0;
    wifi_get_connection_info(connected_network_name, sizeof(connected_network_name),
                             &connected_signal_strength);

    cJSON_AddNumberToObject(json_root, "temperatura", rounded_temperature);
    cJSON_AddNumberToObject(json_root, "humedad", rounded_humidity);
    cJSON_AddNumberToObject(json_root, "co2", rounded_carbon_dioxide_percentage);
    cJSON_AddNumberToObject(json_root, "tvoc", rounded_organic_compounds_percentage);
    cJSON_AddNumberToObject(json_root, "luz", latest_light_percentage);
    cJSON_AddStringToObject(json_root, "fuente_energia", latest_power_source);
    cJSON_AddNumberToObject(json_root, "bateria_v", latest_battery_voltage);
    cJSON_AddNumberToObject(json_root, "bateria_pct", latest_battery_percentage);
    cJSON_AddStringToObject(json_root, "estado_oled", display_get_state_string());
    cJSON_AddBoolToObject(json_root, "reposo_oled", display_is_night_sleep_active());
    cJSON_AddStringToObject(json_root, "wifi_ssid", connected_network_name);
    cJSON_AddNumberToObject(json_root, "wifi_rssi", connected_signal_strength);
    cJSON_AddStringToObject(json_root, "fw_version", FIRMWARE_VERSION);

    xSemaphoreGive(telemetry_data_mutex);

    char *printed = cJSON_PrintUnformatted(json_root);
    if (printed != NULL) {
        strncpy(result_buffer, printed, buffer_capacity - 1);
        result_buffer[buffer_capacity - 1] = '\0';
        cJSON_free(printed);
    } else {
        result_buffer[0] = '\0';
    }
    cJSON_Delete(json_root);
}

static void publish_or_buffer_central_telemetry(void) {
    char values_json[320];
    build_central_values_json(values_json, sizeof(values_json));
    if (values_json[0] == '\0') {
        return;
    }

    int64_t current_milliseconds = get_current_epoch_milliseconds();

    if (broker_connected && broker_client != NULL && !firmware_update_in_progress) {
        flush_offline_queue();
        if (!publish_json_with_timestamp(values_json, current_milliseconds)) {
            xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);
            enqueue_offline_record_locked("NODO_CENTRAL", values_json, current_milliseconds);
            xSemaphoreGive(telemetry_data_mutex);
        }
    } else {
        xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);
        enqueue_offline_record_locked("NODO_CENTRAL", values_json, current_milliseconds);
        xSemaphoreGive(telemetry_data_mutex);
    }
}

void mqtt_notify_night_sleep_state(bool night_sleep_active) {
    if (!broker_connected || broker_client == NULL) {
        return;
    }

    char attribute_update_payload[96];
    snprintf(attribute_update_payload, sizeof(attribute_update_payload),
             "{\"reposo_oled\":%s,\"pantalla_pastillero_reposo\":%s}", night_sleep_active ? "true" : "false",
             night_sleep_active ? "true" : "false");

    esp_mqtt_client_publish(broker_client, "v1/devices/me/attributes", attribute_update_payload, 0, 1, 0);
    ESP_LOGI(LOG_SOURCE, "Estado de reposo nocturno publicado en ThingsBoard: %s", attribute_update_payload);
}

bool mqtt_enqueue_satellite_telemetry(const char *node_id, const char *raw_json_values,
                                      int64_t timestamp_milliseconds) {
    if (node_id == NULL || raw_json_values == NULL) {
        return false;
    }

    cJSON *parsed = cJSON_Parse(raw_json_values);
    if (parsed == NULL || !cJSON_IsObject(parsed)) {
        if (parsed)
            cJSON_Delete(parsed);
        return false;
    }

    cJSON *prefixed = cJSON_CreateObject();
    cJSON *item = NULL;
    cJSON_ArrayForEach(item, parsed) {
        if (item->string != NULL) {
            char key[52];
            snprintf(key, sizeof(key), "%s_%s", node_id, item->string);
            cJSON_AddItemToObject(prefixed, key, cJSON_Duplicate(item, true));
        }
    }
    cJSON_Delete(parsed);

    char *serialized = cJSON_PrintUnformatted(prefixed);
    cJSON_Delete(prefixed);
    if (serialized == NULL) {
        return false;
    }

    int64_t publication_timestamp =
        (timestamp_milliseconds > 0) ? timestamp_milliseconds : get_current_epoch_milliseconds();

    if (broker_connected && broker_client != NULL && !firmware_update_in_progress) {
        if (publish_json_with_timestamp(serialized, publication_timestamp)) {
            cJSON_free(serialized);
            return true;
        }
    }

    ensure_telemetry_data_mutex();
    xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);
    enqueue_offline_record_locked(node_id, serialized, publication_timestamp);
    xSemaphoreGive(telemetry_data_mutex);

    cJSON_free(serialized);
    return true;
}

size_t mqtt_get_offline_queue_count(void) {
    return offline_queue_count;
}

static void telemetry_task(void *parameter) {
    while (1) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TELEMETRY_INTERVAL_MILLISECONDS));
        publish_or_buffer_central_telemetry();
    }
}

static void process_shared_attributes(const char *json_data) {
    cJSON *json_root = cJSON_Parse(json_data);
    if (json_root == NULL)
        return;

    cJSON *shared_attributes = cJSON_GetObjectItem(json_root, "shared");
    if (!shared_attributes)
        shared_attributes = json_root;

    cJSON *item = NULL;

    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_temp_min")) && cJSON_IsNumber(item)) {
        current_thresholds.minimum_warning_temperature = (float)item->valuedouble;
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_temp_crit_min")) && cJSON_IsNumber(item)) {
        current_thresholds.minimum_critical_temperature = (float)item->valuedouble;
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_temp_max")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_warning_temperature = (float)item->valuedouble;
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_temp_crit_max")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_critical_temperature = (float)item->valuedouble;
    }

    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_hum_min")) && cJSON_IsNumber(item)) {
        current_thresholds.minimum_warning_humidity = (float)item->valuedouble;
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_hum_crit_min")) && cJSON_IsNumber(item)) {
        current_thresholds.minimum_critical_humidity = (float)item->valuedouble;
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_hum_max")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_warning_humidity = (float)item->valuedouble;
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_hum_crit_max")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_critical_humidity = (float)item->valuedouble;
    }

    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_co2_warning")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_warning_carbon_dioxide_percentage =
            (item->valuedouble <= 100.0) ? (float)item->valuedouble
                                         : carbon_dioxide_reading_to_percentage((uint16_t)item->valueint);
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_co2_critico")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_critical_carbon_dioxide_percentage =
            (item->valuedouble <= 100.0) ? (float)item->valuedouble
                                         : carbon_dioxide_reading_to_percentage((uint16_t)item->valueint);
    }

    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_tvoc_warning")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_warning_organic_compounds_percentage =
            (item->valuedouble <= 100.0) ? (float)item->valuedouble
                                         : organic_compound_reading_to_percentage((uint16_t)item->valueint);
    }
    if ((item = cJSON_GetObjectItem(shared_attributes, "umbral_tvoc_critico")) && cJSON_IsNumber(item)) {
        current_thresholds.maximum_critical_organic_compounds_percentage =
            (item->valuedouble <= 100.0) ? (float)item->valuedouble
                                         : organic_compound_reading_to_percentage((uint16_t)item->valueint);
    }

    cJSON_Delete(json_root);
    firmware_update_process_shared_attributes(json_data);
}

static void delayed_restart_task(void *parameter) {
    vTaskDelay(pdMS_TO_TICKS(600));
    esp_restart();
}

static void process_remote_procedure_call(const char *topic, int topic_length, const char *json_data) {
    const char *topic_prefix = "v1/devices/me/rpc/request/";
    size_t prefix_text_length = strlen(topic_prefix);
    if ((size_t)topic_length <= prefix_text_length)
        return;

    char request_identifier[32] = {0};
    size_t identifier_length = (size_t)topic_length - prefix_text_length;
    if (identifier_length >= sizeof(request_identifier)) {
        identifier_length = sizeof(request_identifier) - 1;
    }
    memcpy(request_identifier, topic + prefix_text_length, identifier_length);

    cJSON *json_root = cJSON_Parse(json_data);
    if (json_root == NULL)
        return;

    cJSON *method_item = cJSON_GetObjectItem(json_root, "method");
    if (!method_item || !cJSON_IsString(method_item)) {
        cJSON_Delete(json_root);
        return;
    }

    const char *method_name = method_item->valuestring;
    char response_topic[64];
    snprintf(response_topic, sizeof(response_topic), "v1/devices/me/rpc/response/%s", request_identifier);

    if (strcmp(method_name, "start_ota") == 0) {
        esp_mqtt_client_publish(broker_client, response_topic, "{\"status\":\"ota_requested\"}", 0, 1, 0);
        mqtt_request_firmware_update();

    } else if (strcmp(method_name, "test_oled_alerta") == 0) {
        display_trigger_test_alert(10000);
        esp_mqtt_client_publish(broker_client, response_topic, "{\"status\":\"test_alert_10s\"}", 0, 1, 0);

    } else if (strcmp(method_name, "silenciar_alarmas") == 0) {
        display_silence_alarms();
        esp_mqtt_client_publish(broker_client, response_topic, "{\"status\":\"alarms_silenced\"}", 0, 1, 0);

    } else if (strcmp(method_name, "reset_ble_config") == 0) {
        esp_mqtt_client_publish(broker_client, response_topic, "{\"status\":\"restarting_ble\"}", 0, 1, 0);
        xTaskCreate(delayed_restart_task, "remote_restart", 2048, NULL, 5, NULL);

    } else {
        esp_mqtt_client_publish(broker_client, response_topic, "{\"error\":\"unknown_method\"}", 0, 1, 0);
    }

    cJSON_Delete(json_root);
}

static void handle_mqtt_event(void *handler_arguments, esp_event_base_t event_base, int32_t event_identifier,
                              void *event_data) {
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    if (event_identifier == MQTT_EVENT_CONNECTED) {
        broker_connected = true;
        ESP_LOGI(LOG_SOURCE, "Conectado al broker MQTT ThingsBoard");

        esp_mqtt_client_subscribe(broker_client, "v1/devices/me/attributes", 1);
        esp_mqtt_client_subscribe(broker_client, "v1/devices/me/attributes/response/+", 1);
        esp_mqtt_client_subscribe(broker_client, "v1/devices/me/rpc/request/+", 1);

        esp_mqtt_client_publish(
            broker_client, "v1/devices/me/attributes/request/1",
            "{\"sharedKeys\":\"umbral_temp_min,umbral_temp_crit_min,umbral_temp_max,umbral_temp_crit_max,"
            "umbral_hum_min,umbral_hum_crit_min,umbral_hum_max,umbral_hum_crit_max,"
            "umbral_co2_warning,umbral_co2_critico,umbral_tvoc_warning,umbral_tvoc_critico,"
            "targetFwVer,targetFwUrl\"}",
            0, 1, 0);

        char firmware_attribute[64];
        snprintf(firmware_attribute, sizeof(firmware_attribute), "{\"currentFwVer\":\"%s\"}",
                 FIRMWARE_VERSION);
        esp_mqtt_client_publish(broker_client, "v1/devices/me/attributes", firmware_attribute, 0, 1, 0);

        mqtt_publish_telemetry_immediately();

    } else if (event_identifier == MQTT_EVENT_DISCONNECTED) {
        broker_connected = false;
        ESP_LOGW(LOG_SOURCE, "Desconectado del broker MQTT ThingsBoard");

    } else if (event_identifier == MQTT_EVENT_DATA) {
        if (event->topic != NULL && event->data != NULL) {
            char *json_data = malloc(event->data_len + 1);
            if (json_data != NULL) {
                memcpy(json_data, event->data, event->data_len);
                json_data[event->data_len] = '\0';

                if (event->topic_len >= 24 && strncmp(event->topic, "v1/devices/me/attributes", 24) == 0) {
                    process_shared_attributes(json_data);
                } else if (event->topic_len >= 26 &&
                           strncmp(event->topic, "v1/devices/me/rpc/request/", 26) == 0) {
                    process_remote_procedure_call(event->topic, event->topic_len, json_data);
                }

                free(json_data);
            }
        }

    } else if (event_identifier == MQTT_EVENT_ERROR) {
        ESP_LOGE(LOG_SOURCE, "Error MQTT (tipo=%d, tls_err=0x%x, conn_rc=%d)",
                 event->error_handle->error_type, event->error_handle->esp_tls_last_esp_err,
                 event->error_handle->connect_return_code);
    } else if (event_identifier == MQTT_EVENT_PUBLISHED) {
        ESP_LOGI(LOG_SOURCE, "Publicacion confirmada ID : %d", event->msg_id);
    }
}

void mqtt_start_thingsboard(void) {
    ensure_telemetry_data_mutex();

    if (telemetry_task_handle == NULL) {
        xTaskCreate(telemetry_task, "telemetry_task", 4096, NULL, 5, &telemetry_task_handle);
    }

    if (broker_client != NULL) {
        return;
    }

    char device_token[MAXIMUM_TOKEN_LENGTH] = {0};
    read_stored_configuration(NULL, NULL, device_token, NULL);

    if (strlen(device_token) == 0) {
        ESP_LOGE(LOG_SOURCE, "Token de ThingsBoard vacio en SPIFFS");
        return;
    }

    esp_mqtt_client_config_t mqtt_configuration = {
        .broker.address.uri = CONFIG_VWRM_TB_BROKER_URI,
        .credentials.username = device_token,
    };

    if (strncmp(CONFIG_VWRM_TB_BROKER_URI, "mqtts://", 8) == 0 ||
        strncmp(CONFIG_VWRM_TB_BROKER_URI, "ssl://", 6) == 0) {
        mqtt_configuration.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    }

    broker_client = esp_mqtt_client_init(&mqtt_configuration);
    esp_mqtt_client_register_event(broker_client, ESP_EVENT_ANY_ID, handle_mqtt_event, NULL);
    esp_mqtt_client_start(broker_client);
}

void mqtt_update_sensor_telemetry(float temperature_celsius, float humidity_percentage,
                                  float carbon_dioxide_percentage,
                                  float volatile_organic_compounds_percentage) {
    ensure_telemetry_data_mutex();
    xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);
    latest_temperature_celsius = temperature_celsius;
    latest_humidity_percentage = humidity_percentage;
    latest_carbon_dioxide_percentage = carbon_dioxide_percentage;
    latest_organic_compounds_percentage = volatile_organic_compounds_percentage;
    xSemaphoreGive(telemetry_data_mutex);
}

void mqtt_update_analog_telemetry(uint8_t light_percentage, const char *power_source, float battery_voltage,
                                  uint8_t battery_percentage) {
    ensure_telemetry_data_mutex();
    xSemaphoreTake(telemetry_data_mutex, portMAX_DELAY);
    latest_light_percentage = light_percentage;
    latest_battery_voltage = battery_voltage;
    latest_battery_percentage = battery_percentage;
    if (power_source != NULL) {
        strncpy(latest_power_source, power_source, sizeof(latest_power_source) - 1);
        latest_power_source[sizeof(latest_power_source) - 1] = '\0';
    }
    xSemaphoreGive(telemetry_data_mutex);
}

void mqtt_publish_telemetry_immediately(void) {
    if (telemetry_task_handle != NULL) {
        xTaskNotifyGive(telemetry_task_handle);
    }
}

bool mqtt_request_firmware_update(void) {
    if (broker_connected && broker_client != NULL) {
        int msg_id = esp_mqtt_client_publish(broker_client, "v1/devices/me/attributes/request/1",
                                             "{\"sharedKeys\":\"targetFwVer,targetFwUrl\"}", 0, 1, 0);
        return (msg_id >= 0);
    }
    return false;
}

environmental_thresholds_t mqtt_get_thresholds(void) {
    return current_thresholds;
}
