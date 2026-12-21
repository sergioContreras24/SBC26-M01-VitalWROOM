#include "MQTT.h"
#include "OTA.h"
#include "spiffs.h"
#include "flood_detector.h"
#include "ble.h"
#include "sdkconfig.h"
#include "mqtt_client.h"
#include "cJSON.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *LOG_SOURCE = "TB_INUNDACION";
static esp_mqtt_client_handle_t mqtt_client = NULL;
static atomic_bool mqtt_started;
static atomic_bool broker_connected;
static atomic_int pending_packet_identifier;
static atomic_uint confirmed_publications;

enum {
    WATER_SAMPLE_INTERVAL_MILLISECONDS = 100,
    MQTT_STARTUP_WINDOW_MILLISECONDS = 2500,
    MQTT_RETRY_WINDOW_MILLISECONDS = 15000,
    MQTT_CONNECTION_WINDOW_MILLISECONDS = 26000,
    MQTT_RECONNECT_DELAY_MILLISECONDS = 3000
};

static int enqueue_water_telemetry(bool water_detected);

static void send_pending_water_telemetry(void) {
    bool water_detected;
    if (atomic_load(&broker_connected) && atomic_load(&pending_packet_identifier) == 0 &&
        get_pending_water_state(&water_detected)) {
        int packet_identifier = enqueue_water_telemetry(water_detected);
        if (packet_identifier > 0) {
            atomic_store(&pending_packet_identifier, packet_identifier);
        }
    }
}

static void monitor_water_and_sleep_task(void *parameter) {
    TickType_t connected_at = 0;
    TickType_t last_delivery_progress_at = 0;
    unsigned int previous_confirmed = 0;
    bool was_connected = false;
    bool was_waiting = false;

    for (;;) {
        bool water_detected = sample_and_record_water_state();
        if (atomic_load(&mqtt_started)) {
            TickType_t now = xTaskGetTickCount();
            bool connected = atomic_load(&broker_connected);
            bool has_pending = get_pending_water_state(NULL);
            unsigned int confirmed = atomic_load(&confirmed_publications);
            bool waiting = !connected || has_pending;

            if (connected && !was_connected) {
                connected_at = now;
            }
            if (!waiting || !was_waiting || connected != was_connected || confirmed != previous_confirmed) {
                last_delivery_progress_at = now;
            }

            if (connected && has_pending && atomic_load(&pending_packet_identifier) == 0) {
                esp_mqtt_event_t event = {0};
                esp_mqtt_dispatch_custom_event(mqtt_client, &event);
            }

            bool dry_and_synced = !waiting && !water_detected &&
                                  now - connected_at >= pdMS_TO_TICKS(MQTT_STARTUP_WINDOW_MILLISECONDS);
            TickType_t retry_window = pdMS_TO_TICKS(connected ? MQTT_RETRY_WINDOW_MILLISECONDS
                                                              : MQTT_CONNECTION_WINDOW_MILLISECONDS);
            bool retry_later = waiting && now - last_delivery_progress_at >= retry_window;
            if ((dry_and_synced || retry_later) && !bluetooth_client_connected && !firmware_update_active) {
                break;
            }

            previous_confirmed = confirmed;
            was_connected = connected;
            was_waiting = waiting;
        }

        vTaskDelay(pdMS_TO_TICKS(WATER_SAMPLE_INTERVAL_MILLISECONDS));
    }

    esp_mqtt_client_stop(mqtt_client);
    enter_flood_deep_sleep();
    vTaskDelete(NULL);
}

void start_flood_monitoring(void) {
    BaseType_t result = xTaskCreate(monitor_water_and_sleep_task, "monitor_water", 4096, NULL, 5, NULL);
    ESP_ERROR_CHECK(result == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

static void process_shared_attributes(const char *json_data) {
    cJSON *json_root = cJSON_Parse(json_data);
    if (!json_root) {
        return;
    }

    cJSON *shared_attributes = cJSON_GetObjectItem(json_root, "shared");
    if (!shared_attributes) {
        shared_attributes = json_root;
    }

    cJSON *night_start_item = cJSON_GetObjectItem(shared_attributes, "hora_inicio_nocturno");
    cJSON *night_end_item = cJSON_GetObjectItem(shared_attributes, "hora_fin_nocturno");

    if (night_start_item && cJSON_IsNumber(night_start_item)) {
        night_start_hour = night_start_item->valueint;
    }

    if (night_end_item && cJSON_IsNumber(night_end_item)) {
        night_end_hour = night_end_item->valueint;
    }

    cJSON_Delete(json_root);

    process_firmware_shared_attributes(json_data);
}

static void log_broker_error(const esp_mqtt_error_codes_t *error) {
    if (error == NULL) {
        ESP_LOGE(LOG_SOURCE, "MQTT connection error");
    } else if (error->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
        ESP_LOGE(LOG_SOURCE, "MQTT connection refused by broker, return code: %d",
                 error->connect_return_code);
    } else if (error->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
        ESP_LOGE(LOG_SOURCE, "MQTT transport error, socket errno: %d, ESP error: %s, TLS error: %d",
                 error->esp_transport_sock_errno, esp_err_to_name(error->esp_tls_last_esp_err),
                 error->esp_tls_stack_err);
    } else {
        ESP_LOGE(LOG_SOURCE, "MQTT error type: %d", error->error_type);
    }
}

static void set_wifi_power_saving(wifi_ps_type_t power_saving_mode) {
    esp_err_t result = esp_wifi_set_ps(power_saving_mode);
    if (result != ESP_OK) {
        ESP_LOGW(LOG_SOURCE, "Could not set Wi-Fi power saving for MQTT (%s)", esp_err_to_name(result));
    }
}

static void mqtt_event_handler(void *handler_arguments, esp_event_base_t event_base, int32_t event_id,
                               void *event_data) {
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    if (event_id == MQTT_EVENT_BEFORE_CONNECT) {
        set_wifi_power_saving(WIFI_PS_NONE);

        wifi_ap_record_t access_point;
        if (esp_wifi_sta_get_ap_info(&access_point) == ESP_OK) {
            ESP_LOGI(LOG_SOURCE, "MQTT connection attempt, Wi-Fi signal %d dBm, channel %u",
                     access_point.rssi, (unsigned)access_point.primary);
        }

    } else if (event_id == MQTT_EVENT_CONNECTED) {
        set_wifi_power_saving(WIFI_PS_MIN_MODEM);
        ESP_LOGI(LOG_SOURCE, "MQTT broker connected");

        esp_mqtt_client_subscribe(mqtt_client, "v1/devices/me/attributes", 1);
        esp_mqtt_client_subscribe(mqtt_client, "v1/devices/me/attributes/response/+", 1);
        esp_mqtt_client_subscribe(mqtt_client, "v1/devices/me/rpc/request/+", 1);

        esp_mqtt_client_publish(
            mqtt_client, "v1/devices/me/attributes/request/1",
            "{\"sharedKeys\":\"hora_inicio_nocturno,hora_fin_nocturno,targetFwUrl,targetFwVer\"}", 0, 1, 0);

        char firmware_message[64];
        snprintf(firmware_message, sizeof(firmware_message), "{\"currentFwVer\":\"%s\"}", FIRMWARE_VERSION);
        esp_mqtt_client_publish(mqtt_client, "v1/devices/me/attributes", firmware_message, 0, 1, 0);

        atomic_store(&broker_connected, true);
        send_pending_water_telemetry();

    } else if (event_id == MQTT_USER_EVENT) {
        send_pending_water_telemetry();

    } else if (event_id == MQTT_EVENT_PUBLISHED) {
        int packet_identifier = atomic_load(&pending_packet_identifier);
        if (packet_identifier > 0 && event->msg_id == packet_identifier) {
            confirm_pending_water_state();
            atomic_fetch_add(&confirmed_publications, 1);
            atomic_store(&pending_packet_identifier, 0);
            send_pending_water_telemetry();
        }

    } else if (event_id == MQTT_EVENT_DISCONNECTED) {
        atomic_store(&broker_connected, false);

    } else if (event_id == MQTT_EVENT_DATA) {
        if (strncmp(event->topic, "v1/devices/me/attributes", 24) == 0) {
            char *json_data = malloc(event->data_len + 1);

            if (json_data) {
                memcpy(json_data, event->data, event->data_len);
                json_data[event->data_len] = '\0';

                process_shared_attributes(json_data);
                free(json_data);
            }
        }

    } else if (event_id == MQTT_EVENT_ERROR) {
        log_broker_error(event->error_handle);
        atomic_store(&broker_connected, false);
    }
}

void start_thingsboard(void) {
    if (mqtt_client != NULL) {
        return;
    }

    char device_token[MAXIMUM_TOKEN_LENGTH] = {0};

    if (!read_stored_configuration(NULL, NULL, device_token)) {
        ESP_LOGW(LOG_SOURCE, "Could not read the saved configuration");
    }
    if (device_token[0] == '\0') {
        ESP_LOGW(LOG_SOURCE, "No ThingsBoard device token is configured");
    }

    esp_mqtt_client_config_t mqtt_configuration = {
        .broker.address.uri = CONFIG_VWRM_TB_BROKER_URI,
        .credentials.username = device_token,
        .network.reconnect_timeout_ms = MQTT_RECONNECT_DELAY_MILLISECONDS,
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_configuration);
    if (mqtt_client == NULL) {
        ESP_LOGE(LOG_SOURCE, "No se pudo inicializar el cliente MQTT");
        enter_flood_deep_sleep();
        return;
    }

    if (esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL) != ESP_OK ||
        esp_mqtt_client_start(mqtt_client) != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "No se pudo iniciar el cliente MQTT");
        esp_mqtt_client_destroy(mqtt_client);
        mqtt_client = NULL;
        enter_flood_deep_sleep();
        return;
    }
    atomic_store(&mqtt_started, true);
}

static int enqueue_water_telemetry(bool water_detected) {
    cJSON *json_root = cJSON_CreateObject();
    if (!json_root) {
        return -1;
    }

    char current_time_string[16];
    get_formatted_current_time(current_time_string, sizeof(current_time_string));

    uint8_t battery_percentage = get_battery_percentage();

    cJSON_AddStringToObject(json_root, "hora_actual", current_time_string);
    cJSON_AddBoolToObject(json_root, "inundacion", water_detected);
    cJSON_AddBoolToObject(json_root, "horario_nocturno", is_night_time());
    cJSON_AddNumberToObject(json_root, "bateria_pct", battery_percentage);

    char *payload = cJSON_PrintUnformatted(json_root);
    cJSON_Delete(json_root);
    if (payload == NULL) {
        return -1;
    }

    int message_identifier_value =
        esp_mqtt_client_enqueue(mqtt_client, "v1/devices/me/telemetry", payload, 0, 1, 0, false);
    if (message_identifier_value > 0) {
        ESP_LOGI(LOG_SOURCE, "Telemetria en cola: %s", payload);
    }

    cJSON_free(payload);
    return message_identifier_value;
}
