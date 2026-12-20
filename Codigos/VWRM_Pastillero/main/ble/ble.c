#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "ble.h"

#include "button.h"
#include "mailbox.h"
#include "storage.h"
#include "wifi.h"

#define APPLICATION_ID 0x55
#define SERVICE_UUID 0x00FF
#define CHARACTERISTIC_UUID 0xFF01
#define HANDLE_COUNT 4
#define MESSAGE_FIELD_SEPARATOR ";"
#define NEW_PIN_PREFIX "NEWPIN:"
#define NODE_KEY_PREFIX "SATKEY:"
#define BACKUP_ACCESS_POINT_COMMAND "AP"
#define INFORMATION_BUFFER_SIZE 96
#define RECEIVED_MESSAGE_SIZE (SSID_BUFFER_SIZE + PASSWORD_BUFFER_SIZE + TOKEN_BUFFER_SIZE + 16)
#define RESTART_DELAY_MS 500
#define UNKNOWN_VALUE "N/A"
#define MANAGER_TICK_MS 200
#define MANAGER_TASK_STACK_SIZE 3072
#define MANAGER_TASK_PRIORITY 3
#define SECONDS_PER_MINUTE 60
#define MILLISECONDS_PER_SECOND 1000

static const char *TAG = "BLE_PASTILLERO";

static esp_gatt_if_t gatts_interface_handle = ESP_GATT_IF_NONE;
static uint16_t characteristic_handle = 0;
static bool bluetooth_active = false;
static bool phone_connected = false;

static uint8_t raw_advertising_data[] = {
    0x02, 0x01, 0x06, 0x02, 0x0A, 0xEB, 0x10, 0x09, 'V', 'W', 'R', 'M', '_', 'P', 'a', 's', 't', 'i', 'l', 'l', 'e', 'r', 'o',
};

static esp_ble_adv_params_t advertising_parameters = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static void send_status(esp_ble_gatts_cb_param_t *parameter, esp_gatt_status_t status)
{
    if (!parameter->write.need_rsp) {
        return;
    }

    esp_ble_gatts_send_response(gatts_interface_handle, parameter->write.conn_id, parameter->write.trans_id, status, NULL);
}

static void handle_read(esp_ble_gatts_cb_param_t *parameter)
{
    esp_gatt_rsp_t response;
    char ssid[SSID_BUFFER_SIZE] = UNKNOWN_VALUE;
    char token[TOKEN_BUFFER_SIZE] = "";
    char information[INFORMATION_BUFFER_SIZE];

    memset(&response, 0, sizeof(response));
    response.attr_value.handle = parameter->read.handle;

    storage_read_credentials(ssid, NULL, token);

    snprintf(information, sizeof(information), "SSID:%s|TOKEN:%s|CLAVE_NODOS:%s|PIN_REQ", ssid, (token[0] != '\0') ? "si" : "no",
             mailbox_has_node_key() ? "si" : "no");

    response.attr_value.len = strnlen(information, sizeof(information));
    memcpy(response.attr_value.value, information, response.attr_value.len);

    esp_ble_gatts_send_response(gatts_interface_handle, parameter->read.conn_id, parameter->read.trans_id, ESP_GATT_OK,
                                &response);
}

static esp_gatt_status_t status_from_result(bool success)
{
    return success ? ESP_GATT_OK : ESP_GATT_INVALID_ATTR_LEN;
}

static void handle_write(esp_ble_gatts_cb_param_t *parameter)
{
    char message[RECEIVED_MESSAGE_SIZE];
    char *context;

    if (parameter->write.handle != characteristic_handle) {
        send_status(parameter, ESP_GATT_INVALID_HANDLE);

        return;
    }

    ESP_LOGI(TAG, "Solicitud de configuracion recibida por Bluetooth");

    size_t message_length = (parameter->write.len < sizeof(message) - 1) ? parameter->write.len : sizeof(message) - 1;

    memcpy(message, parameter->write.value, message_length);
    message[message_length] = '\0';

    char *pin = strtok_r(message, MESSAGE_FIELD_SEPARATOR, &context);
    char *first_field = strtok_r(NULL, MESSAGE_FIELD_SEPARATOR, &context);
    char *second_field = strtok_r(NULL, MESSAGE_FIELD_SEPARATOR, &context);
    char *third_field = strtok_r(NULL, MESSAGE_FIELD_SEPARATOR, &context);

    if (pin == NULL || !mailbox_is_pin_correct(pin)) {
        ESP_LOGW(TAG, "Acceso denegado: PIN de seguridad incorrecto");
        send_status(parameter, ESP_GATT_WRITE_NOT_PERMIT);

        return;
    }

    if (first_field == NULL) {
        ESP_LOGE(TAG, "Formato incorrecto. Usa: PIN;SSID;PASSWORD o PIN;SSID;PASSWORD;TOKEN");
        send_status(parameter, ESP_GATT_INVALID_ATTR_LEN);

        return;
    }

    if (strncmp(first_field, NEW_PIN_PREFIX, strlen(NEW_PIN_PREFIX)) == 0) {
        send_status(parameter, status_from_result(mailbox_set_pin(first_field + strlen(NEW_PIN_PREFIX))));

        return;
    }

    if (strncmp(first_field, NODE_KEY_PREFIX, strlen(NODE_KEY_PREFIX)) == 0) {
        bool stored = mailbox_set_node_key(first_field + strlen(NODE_KEY_PREFIX));

        ESP_LOGI(TAG, "Clave de nodos %s", stored ? "guardada" : "rechazada");
        send_status(parameter, status_from_result(stored));

        return;
    }

    if (strcmp(first_field, BACKUP_ACCESS_POINT_COMMAND) == 0) {
        send_status(parameter, status_from_result(mailbox_set_backup_access_point(second_field, third_field)));

        return;
    }

    if (second_field == NULL) {
        ESP_LOGE(TAG, "Formato incorrecto. Usa: PIN;SSID;PASSWORD o PIN;SSID;PASSWORD;TOKEN");
        send_status(parameter, ESP_GATT_INVALID_ATTR_LEN);

        return;
    }

    ESP_LOGI(TAG, "PIN correcto. Guardando red WiFi: %s", first_field);

    if (!storage_write_credentials(first_field, second_field, third_field)) {
        send_status(parameter, ESP_GATT_INTERNAL_ERROR);

        return;
    }

    send_status(parameter, ESP_GATT_OK);
    ESP_LOGI(TAG, "Configuracion guardada en memoria. Reiniciando dispositivo...");

    vTaskDelay(pdMS_TO_TICKS(RESTART_DELAY_MS));
    esp_restart();
}

static void profile_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t interface, esp_ble_gatts_cb_param_t *parameter)
{
    switch (event) {
    case ESP_GATTS_REG_EVT: {
        gatts_interface_handle = interface;
        esp_ble_gap_config_adv_data_raw(raw_advertising_data, sizeof(raw_advertising_data));

        esp_gatt_srvc_id_t service_identifier = {
            .id = {.uuid = {.len = ESP_UUID_LEN_16, .uuid = {.uuid16 = SERVICE_UUID}}, .inst_id = 0x00},
            .is_primary = true,
        };

        esp_ble_gatts_create_service(interface, &service_identifier, HANDLE_COUNT);
        break;
    }

    case ESP_GATTS_CREATE_EVT: {
        esp_bt_uuid_t characteristic_uuid = {
            .len = ESP_UUID_LEN_16,
            .uuid = {.uuid16 = CHARACTERISTIC_UUID},
        };

        esp_ble_gatts_start_service(parameter->create.service_handle);
        esp_ble_gatts_add_char(parameter->create.service_handle, &characteristic_uuid, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                               ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE, NULL, NULL);
        break;
    }

    case ESP_GATTS_ADD_CHAR_EVT:
        characteristic_handle = parameter->add_char.attr_handle;
        break;

    case ESP_GATTS_READ_EVT:
        handle_read(parameter);
        break;

    case ESP_GATTS_WRITE_EVT:
        handle_write(parameter);
        break;

    case ESP_GATTS_CONNECT_EVT:
        phone_connected = true;
        ESP_LOGI(TAG, "Movil conectado por Bluetooth");
        break;

    case ESP_GATTS_DISCONNECT_EVT:
        phone_connected = false;
        ESP_LOGI(TAG, "Movil desconectado. Reanudando anuncio Bluetooth...");
        esp_ble_gap_start_advertising(&advertising_parameters);
        break;

    default:
        break;
    }
}

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *parameter)
{
    if (event == ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT) {
        esp_ble_gap_start_advertising(&advertising_parameters);
    }
}

static void gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t interface, esp_ble_gatts_cb_param_t *parameter)
{
    if (event == ESP_GATTS_REG_EVT) {
        if (parameter->reg.app_id == APPLICATION_ID) {
            profile_event_handler(event, interface, parameter);
        }

        return;
    }

    if (interface == ESP_GATT_IF_NONE || interface == gatts_interface_handle) {
        profile_event_handler(event, interface, parameter);
    }
}

static void bluetooth_turn_on(void)
{
    static bool classic_memory_released = false;

    if (bluetooth_active) {
        return;
    }

    if (!classic_memory_released) {
        esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
        classic_memory_released = true;
    }

    esp_bt_controller_config_t controller_configuration = BT_CONTROLLER_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_bt_controller_init(&controller_configuration));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));

    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    ESP_ERROR_CHECK(esp_ble_gatts_register_callback(gatts_event_handler));
    ESP_ERROR_CHECK(esp_ble_gap_register_callback(gap_event_handler));
    ESP_ERROR_CHECK(esp_ble_gatts_app_register(APPLICATION_ID));

    bluetooth_active = true;
    ESP_LOGI(TAG, "Servidor Bluetooth 'VWRM_Pastillero' activo (protegido con PIN)");
}

static void bluetooth_turn_off(void)
{
    if (!bluetooth_active) {
        return;
    }

    esp_ble_gap_stop_advertising();

    esp_bluedroid_disable();
    esp_bluedroid_deinit();

    esp_bt_controller_disable();
    esp_bt_controller_deinit();

    gatts_interface_handle = ESP_GATT_IF_NONE;
    bluetooth_active = false;
    phone_connected = false;
    ESP_LOGI(TAG, "Servidor Bluetooth apagado");
}

static void manager_task(void *argument)
{
    const int idle_ticks_limit = CONFIG_BLUETOOTH_AUTO_OFF_MIN * SECONDS_PER_MINUTE * MILLISECONDS_PER_SECOND / MANAGER_TICK_MS;
    const int long_press_ticks = CONFIG_BLUETOOTH_LONG_PRESS_MS / MANAGER_TICK_MS;
    int idle_ticks = 0;
    int pressed_ticks = 0;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(MANAGER_TICK_MS));

        pressed_ticks = button_is_pressed() ? pressed_ticks + 1 : 0;

        if (pressed_ticks >= long_press_ticks) {
            pressed_ticks = 0;
            idle_ticks = 0;

            if (!bluetooth_active) {
                ESP_LOGI(TAG, "Pulsacion larga: encendiendo Bluetooth");
                bluetooth_turn_on();
            }

            continue;
        }

        if (!wifi_is_connected_to_main_network()) {
            idle_ticks = 0;
            bluetooth_turn_on();

            continue;
        }

        if (!bluetooth_active) {
            continue;
        }

        idle_ticks = phone_connected ? 0 : idle_ticks + 1;

        if (idle_ticks >= idle_ticks_limit) {
            ESP_LOGI(TAG, "WiFi principal estable: apagando Bluetooth para ahorrar energia");
            bluetooth_turn_off();
            idle_ticks = 0;
        }
    }
}

void ble_server_start(void)
{
    bluetooth_turn_on();
    xTaskCreate(manager_task, "ble_manager", MANAGER_TASK_STACK_SIZE, NULL, MANAGER_TASK_PRIORITY, NULL);
}
