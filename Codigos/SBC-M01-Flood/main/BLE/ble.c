#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatt_common_api.h"
#include "esp_gatts_api.h"
#include "esp_log.h"
#include "ble.h"
#include "provisioning.h"
#include "spiffs.h"

#define BLUETOOTH_DEVICE_NAME "VWRM_Inundacion"
#define BLUETOOTH_APPLICATION_ID 0x55
#define BLUETOOTH_SERVICE_IDENTIFIER 0x00FF
#define BLUETOOTH_CHARACTERISTIC_IDENTIFIER 0xFF01
#define HANDLE_COUNT 4
#define LOCAL_MAXIMUM_TRANSMISSION_UNIT 512
#define MAXIMUM_MESSAGE_LENGTH 256

static const char *LOG_SOURCE = "BLE";

atomic_bool bluetooth_client_connected;
static uint16_t characteristic_value_handle = 0;

static char write_buffer[MAXIMUM_MESSAGE_LENGTH];
static uint16_t write_length = 0;
static bool valid_write = true;

static uint8_t advertisement_data[3 + 3 + 2 + sizeof(BLUETOOTH_DEVICE_NAME) - 1];
static uint16_t advertisement_length = 0;

static esp_ble_adv_params_t advertisement_parameters = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static void build_advertising_data(void) {
    size_t device_name_length = sizeof(BLUETOOTH_DEVICE_NAME) - 1;
    uint8_t *write_position = advertisement_data;

    *write_position++ = 0x02;
    *write_position++ = 0x01;
    *write_position++ = 0x06;
    *write_position++ = 0x02;
    *write_position++ = 0x0A;
    *write_position++ = 0xEB;
    *write_position++ = (uint8_t)(device_name_length + 1);
    *write_position++ = 0x09;
    memcpy(write_position, BLUETOOTH_DEVICE_NAME, device_name_length);
    write_position += device_name_length;

    advertisement_length = (uint16_t)(write_position - advertisement_data);
}

static esp_gatt_status_t process_message(const uint8_t *announcement_bytes, uint16_t length) {
    char message_text[MAXIMUM_MESSAGE_LENGTH];

    if (length == 0 || length >= sizeof(message_text) || memchr(announcement_bytes, '\0', length) != NULL) {

        return ESP_GATT_INVALID_ATTR_LEN;
    }

    memcpy(message_text, announcement_bytes, length);
    message_text[length] = '\0';

    provisioning_result_t operation_outcome = provisioning_process_message(message_text, true);

    ESP_LOGI(LOG_SOURCE, "Resultado: %s", provisioning_result_text(operation_outcome));

    if (operation_outcome == PROVISIONING_OK) {
        provisioning_restart_soon();

        return ESP_GATT_OK;
    }

    return (operation_outcome == PROVISIONING_INVALID_FORMAT) ? ESP_GATT_INVALID_ATTR_LEN
                                                              : ESP_GATT_WRITE_NOT_PERMIT;
}

static void bluetooth_server_event_handler(esp_gatts_cb_event_t reported_event, esp_gatt_if_t gatts_if,
                                           esp_ble_gatts_cb_param_t *callback_parameters) {
    switch (reported_event) {

    case ESP_GATTS_REG_EVT: {
        esp_ble_gap_config_adv_data_raw(advertisement_data, advertisement_length);

        esp_gatt_srvc_id_t bluetooth_service = {
            .id = {.uuid = {.len = ESP_UUID_LEN_16, .uuid = {.uuid16 = BLUETOOTH_SERVICE_IDENTIFIER}},
                   .inst_id = 0x00},
            .is_primary = true,
        };
        esp_ble_gatts_create_service(gatts_if, &bluetooth_service, HANDLE_COUNT);
        break;
    }

    case ESP_GATTS_CREATE_EVT: {
        esp_bt_uuid_t bluetooth_identifier = {.len = ESP_UUID_LEN_16,
                                              .uuid = {.uuid16 = BLUETOOTH_CHARACTERISTIC_IDENTIFIER}};

        esp_ble_gatts_start_service(callback_parameters->create.service_handle);
        esp_ble_gatts_add_char(callback_parameters->create.service_handle, &bluetooth_identifier,
                               ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                               ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE, NULL, NULL);
        break;
    }

    case ESP_GATTS_ADD_CHAR_EVT:
        characteristic_value_handle = callback_parameters->add_char.attr_handle;
        break;

    case ESP_GATTS_READ_EVT: {
        esp_gatt_rsp_t reply;
        char SSID[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
        char token[MAXIMUM_TOKEN_LENGTH] = {0};
        char text_value[64];

        memset(&reply, 0, sizeof(reply));
        reply.attr_value.handle = callback_parameters->read.handle;

        read_stored_configuration(SSID, NULL, token);
        snprintf(text_value, sizeof(text_value), "SSID:%s|TOKEN:%s|PIN_REQ", SSID, token[0] ? "SI" : "NO");

        reply.attr_value.len = strlen(text_value);
        memcpy(reply.attr_value.value, text_value, reply.attr_value.len);
        esp_ble_gatts_send_response(gatts_if, callback_parameters->read.conn_id,
                                    callback_parameters->read.trans_id, ESP_GATT_OK, &reply);
        break;
    }

    case ESP_GATTS_WRITE_EVT: {
        if (callback_parameters->write.handle != characteristic_value_handle) {
            break;
        }

        if (callback_parameters->write.is_prep) {

            esp_gatt_rsp_t reply;

            if (callback_parameters->write.offset == 0) {
                write_length = 0;
                valid_write = true;
            }
            if (callback_parameters->write.offset != write_length ||
                callback_parameters->write.offset + callback_parameters->write.len >= sizeof(write_buffer)) {
                valid_write = false;
            } else {
                memcpy(write_buffer + callback_parameters->write.offset, callback_parameters->write.value,
                       callback_parameters->write.len);
                write_length = callback_parameters->write.offset + callback_parameters->write.len;
            }

            if (callback_parameters->write.need_rsp) {
                memset(&reply, 0, sizeof(reply));
                reply.attr_value.handle = callback_parameters->write.handle;
                reply.attr_value.offset = callback_parameters->write.offset;
                if (valid_write) {
                    reply.attr_value.len = callback_parameters->write.len;
                    memcpy(reply.attr_value.value, callback_parameters->write.value,
                           callback_parameters->write.len);
                }
                esp_gatt_status_t state = valid_write ? ESP_GATT_OK : ESP_GATT_INVALID_OFFSET;
                esp_ble_gatts_send_response(gatts_if, callback_parameters->write.conn_id,
                                            callback_parameters->write.trans_id, state, &reply);
            }
            break;
        }

        esp_gatt_status_t state =
            process_message(callback_parameters->write.value, callback_parameters->write.len);

        if (callback_parameters->write.need_rsp) {
            esp_ble_gatts_send_response(gatts_if, callback_parameters->write.conn_id,
                                        callback_parameters->write.trans_id, state, NULL);
        }
        break;
    }

    case ESP_GATTS_EXEC_WRITE_EVT: {
        esp_gatt_status_t state = ESP_GATT_INVALID_ATTR_LEN;

        if (callback_parameters->exec_write.exec_write_flag == ESP_GATT_PREP_WRITE_EXEC && valid_write) {
            state = process_message((const uint8_t *)write_buffer, write_length);
        }
        write_length = 0;
        valid_write = true;
        esp_ble_gatts_send_response(gatts_if, callback_parameters->exec_write.conn_id,
                                    callback_parameters->exec_write.trans_id, state, NULL);
        break;
    }

    case ESP_GATTS_CONNECT_EVT:
        atomic_store(&bluetooth_client_connected, true);
        ESP_LOGI(LOG_SOURCE, "Movil conectado por Bluetooth");
        break;

    case ESP_GATTS_DISCONNECT_EVT:
        write_length = 0;
        valid_write = true;
        atomic_store(&bluetooth_client_connected, false);
        ESP_LOGI(LOG_SOURCE, "Movil desconectado, se vuelve a anunciar");
        esp_ble_gap_start_advertising(&advertisement_parameters);
        break;

    default:
        break;
    }
}

static void gap_event_handler(esp_gap_ble_cb_event_t reported_event,
                              esp_ble_gap_cb_param_t *callback_parameters) {
    if (reported_event == ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT) {
        esp_ble_gap_start_advertising(&advertisement_parameters);
    }
}

void bluetooth_server_start(void) {
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_ENABLED) {
        return;
    }

    ESP_LOGI(LOG_SOURCE, "Configurando Bluetooth...");

    build_advertising_data();

    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);

    esp_bt_controller_config_t controller = BT_CONTROLLER_INIT_CONFIG_DEFAULT();

    if (esp_bt_controller_init(&controller) != ESP_OK ||
        esp_bt_controller_enable(ESP_BT_MODE_BLE) != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "No se ha podido iniciar el controlador Bluetooth");
        bluetooth_server_deinitialize();
        return;
    }

    if (esp_bluedroid_init() != ESP_OK || esp_bluedroid_enable() != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "No se ha podido iniciar Bluedroid");
        bluetooth_server_deinitialize();
        return;
    }

    esp_ble_gatts_register_callback(bluetooth_server_event_handler);
    esp_ble_gap_register_callback(gap_event_handler);
    esp_ble_gatt_set_local_mtu(LOCAL_MAXIMUM_TRANSMISSION_UNIT);
    esp_ble_gatts_app_register(BLUETOOTH_APPLICATION_ID);

    ESP_LOGI(LOG_SOURCE, "Bluetooth activo como '%s'", BLUETOOTH_DEVICE_NAME);
}

void bluetooth_server_deinitialize(void) {
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_ENABLED) {
        esp_ble_gap_stop_advertising();
        esp_bluedroid_disable();
    }
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_INITIALIZED) {
        esp_bluedroid_deinit();
    }
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_ENABLED) {
        esp_bt_controller_disable();
    }
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_INITED) {
        esp_bt_controller_deinit();
    }
    atomic_store(&bluetooth_client_connected, false);
}
