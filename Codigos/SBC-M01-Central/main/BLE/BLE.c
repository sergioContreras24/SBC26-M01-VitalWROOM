#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatt_common_api.h"
#include "esp_gatts_api.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "spiffs.h"
#include "wifi.h"
#include "BLE.h"

static const char *LOG_SOURCE = "BLUETOOTH_CENTRAL";

#define APPLICATION_IDENTIFIER 0x55
#define SERVICE_IDENTIFIER 0x00FF
#define CHARACTERISTIC_IDENTIFIER 0xFF01
#define NUMBER_OF_HANDLES 4

static uint16_t global_server_interface = ESP_GATT_IF_NONE;
static uint16_t characteristic_handle = 0;
static bool bluetooth_active = false;
static bool bluetooth_memory_released = false;
bool bluetooth_client_connected = false;

static uint8_t raw_advertising_data[] = {0x02, 0x01, 0x06, 0x02, 0x0A, 0xEB, 0x0D, 0x09, 'V', 'W',
                                         'R',  'M',  '_',  'C',  'e',  'n',  't',  'r',  'a', 'l'};

static esp_ble_adv_params_t advertising_parameters = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static void handle_profile_event(esp_gatts_cb_event_t event, esp_gatt_if_t server_interface,
                                 esp_ble_gatts_cb_param_t *parameter) {
    switch (event) {
    case ESP_GATTS_REG_EVT: {
        global_server_interface = server_interface;
        esp_ble_gap_config_adv_data_raw(raw_advertising_data, sizeof(raw_advertising_data));

        esp_gatt_srvc_id_t service_identifier = {
            .id = {.uuid = {.len = ESP_UUID_LEN_16, .uuid = {.uuid16 = SERVICE_IDENTIFIER}}, .inst_id = 0x00},
            .is_primary = true};

        esp_ble_gatts_create_service(server_interface, &service_identifier, NUMBER_OF_HANDLES);
        break;
    }

    case ESP_GATTS_CREATE_EVT: {
        esp_ble_gatts_start_service(parameter->create.service_handle);

        esp_bt_uuid_t characteristic_identifier = {.len = ESP_UUID_LEN_16,
                                                   .uuid = {.uuid16 = CHARACTERISTIC_IDENTIFIER}};

        esp_ble_gatts_add_char(parameter->create.service_handle, &characteristic_identifier,
                               ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                               ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE, NULL, NULL);
        break;
    }

    case ESP_GATTS_ADD_CHAR_EVT: {
        characteristic_handle = parameter->add_char.attr_handle;
        break;
    }

    case ESP_GATTS_READ_EVT: {
        esp_gatt_rsp_t read_response;
        memset(&read_response, 0, sizeof(esp_gatt_rsp_t));
        read_response.attr_value.handle = parameter->read.handle;

        char current_ssid[MAXIMUM_NETWORK_NAME_LENGTH] = "N/A";
        char unused_password_buffer[MAXIMUM_PASSWORD_LENGTH];
        char current_token[MAXIMUM_TOKEN_LENGTH] = "N/A";

        read_stored_configuration(current_ssid, unused_password_buffer, current_token, NULL);

        char status_information[96];
        snprintf(status_information, sizeof(status_information), "SSID:%s|TOKEN:%.8s...|PIN_REQUIRED",
                 current_ssid, current_token);

        read_response.attr_value.len = strlen(status_information);
        memcpy(read_response.attr_value.value, status_information, read_response.attr_value.len);

        esp_ble_gatts_send_response(server_interface, parameter->read.conn_id, parameter->read.trans_id,
                                    ESP_GATT_OK, &read_response);
        break;
    }

    case ESP_GATTS_WRITE_EVT: {
        if (parameter->write.handle == characteristic_handle) {
            ESP_LOGI(LOG_SOURCE, "Solicitud de configuracion recibida por Bluetooth");

            char received_message[MAXIMUM_NETWORK_NAME_LENGTH + MAXIMUM_PASSWORD_LENGTH +
                                  MAXIMUM_TOKEN_LENGTH + MAXIMUM_PIN_LENGTH + 32];
            int message_length = parameter->write.len < (int)sizeof(received_message) - 1
                                     ? parameter->write.len
                                     : (int)sizeof(received_message) - 1;

            memcpy(received_message, parameter->write.value, message_length);
            received_message[message_length] = '\0';
            received_message[strcspn(received_message, "\r\n")] = '\0';

            char stored_security_pin[MAXIMUM_PIN_LENGTH] = {0};
            if (!read_stored_configuration(NULL, NULL, NULL, stored_security_pin) ||
                strlen(stored_security_pin) == 0) {
                strncpy(stored_security_pin, CONFIG_VWRM_DEFAULT_SECURITY_PIN, MAXIMUM_PIN_LENGTH - 1);
            }

            char *entered_pin = strtok(received_message, ";");
            char *second_field = strtok(NULL, ";");

            if (entered_pin == NULL || strlen(entered_pin) == 0 ||
                strcmp(entered_pin, stored_security_pin) != 0) {
                ESP_LOGW(LOG_SOURCE, "PIN de seguridad incorrecto en BLE");
                esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                            parameter->write.trans_id, ESP_GATT_WRITE_NOT_PERMIT, NULL);
                break;
            }

            if (second_field != NULL && strncmp(second_field, "NEWPIN:", 7) == 0) {
                const char *new_pin = second_field + 7;
                if (strlen(new_pin) > 0 && update_stored_security_pin(new_pin)) {
                    esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                                parameter->write.trans_id, ESP_GATT_OK, NULL);
                    ESP_LOGI(LOG_SOURCE, "PIN actualizado por BLE");
                } else {
                    esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                                parameter->write.trans_id, ESP_GATT_INVALID_ATTR_LEN, NULL);
                }
                break;
            }

            if (second_field != NULL && strncmp(second_field, "AP:", 3) == 0) {
                const char *access_point_name = second_field + 3;
                const char *access_point_password = strtok(NULL, "");
                size_t password_length = access_point_password != NULL ? strlen(access_point_password) : 0;
                esp_gatt_status_t status = ESP_GATT_INVALID_ATTR_LEN;
                if (strlen(access_point_name) < MAXIMUM_NETWORK_NAME_LENGTH &&
                    access_point_name[0] != ' ' && password_length >= 8 && password_length <= 63 &&
                    access_point_password[0] != ' ' && strchr(access_point_password, ';') == NULL) {
                    if (access_point_name[0] == '\0') {
                        access_point_name = FALLBACK_ACCESS_POINT_NAME;
                    }
                    status = write_access_point_configuration(access_point_name, access_point_password)
                                 ? ESP_GATT_OK
                                 : ESP_GATT_ERROR;
                }

                esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                            parameter->write.trans_id, status, NULL);
                if (status == ESP_GATT_OK) {
                    vTaskDelay(pdMS_TO_TICKS(500));
                    esp_restart();
                }
                break;
            }

            char normalized_node[20];
            if (second_field != NULL &&
                normalize_node_identifier(second_field, normalized_node, sizeof(normalized_node))) {
                char *satellite_network_name = strtok(NULL, ";");
                char *satellite_password = strtok(NULL, ";");
                char *satellite_device_token = strtok(NULL, ";");

                if (satellite_network_name != NULL && strlen(satellite_network_name) > 0 &&
                    satellite_password != NULL &&
                    queue_satellite_credentials(normalized_node, satellite_network_name, satellite_password,
                                                satellite_device_token)) {
                    esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                                parameter->write.trans_id, ESP_GATT_OK, NULL);
                    ESP_LOGI(LOG_SOURCE, "Credenciales encoladas por BLE para %s", normalized_node);
                } else {
                    esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                                parameter->write.trans_id, ESP_GATT_INVALID_ATTR_LEN, NULL);
                }
                break;
            }

            char *network_name = second_field;
            char *network_password = strtok(NULL, ";");
            char *device_token = strtok(NULL, ";");

            if (network_name != NULL && strlen(network_name) > 0 && network_password != NULL) {
                if (write_stored_configuration(network_name, network_password, device_token, NULL)) {
                    esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                                parameter->write.trans_id, ESP_GATT_OK, NULL);
                    ESP_LOGI(LOG_SOURCE, "Credenciales centrales actualizadas por BLE. Reiniciando...");
                    vTaskDelay(pdMS_TO_TICKS(500));
                    esp_restart();
                } else {
                    esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                                parameter->write.trans_id, ESP_GATT_ERROR, NULL);
                }
            } else {
                ESP_LOGE(LOG_SOURCE,
                         "Formato BLE invalido. Usa PIN;SSID;PASS[;TOKEN] o PIN;ID_NODO;SSID;PASS;TOKEN");
                esp_ble_gatts_send_response(server_interface, parameter->write.conn_id,
                                            parameter->write.trans_id, ESP_GATT_INVALID_ATTR_LEN, NULL);
            }
        }
        break;
    }

    case ESP_GATTS_CONNECT_EVT: {
        bluetooth_client_connected = true;
        ESP_LOGI(LOG_SOURCE, "Dispositivo conectado por Bluetooth");
        break;
    }

    case ESP_GATTS_DISCONNECT_EVT: {
        bluetooth_client_connected = false;
        if (bluetooth_active) {
            esp_ble_gap_start_advertising(&advertising_parameters);
        }
        break;
    }

    default:
        break;
    }
}

static void handle_advertising_event(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *parameter) {
    if (event == ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT && bluetooth_active) {
        esp_ble_gap_start_advertising(&advertising_parameters);
    }
}

static void handle_server_event(esp_gatts_cb_event_t event, esp_gatt_if_t server_interface,
                                esp_ble_gatts_cb_param_t *parameter) {
    if (event == ESP_GATTS_REG_EVT && parameter->reg.app_id == APPLICATION_IDENTIFIER) {
        handle_profile_event(event, server_interface, parameter);
        return;
    }

    if (server_interface == ESP_GATT_IF_NONE || server_interface == global_server_interface) {
        handle_profile_event(event, server_interface, parameter);
    }
}

void bluetooth_server_initialize(void) {
    if (bluetooth_active) {
        return;
    }

    if (!bluetooth_memory_released) {
        ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
        bluetooth_memory_released = true;
    }

    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_IDLE) {
        esp_bt_controller_config_t controller_configuration = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_bt_controller_init(&controller_configuration));
    }
    if (esp_bt_controller_get_status() != ESP_BT_CONTROLLER_STATUS_ENABLED) {
        ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    }

    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_UNINITIALIZED) {
        ESP_ERROR_CHECK(esp_bluedroid_init());
    }
    if (esp_bluedroid_get_status() != ESP_BLUEDROID_STATUS_ENABLED) {
        ESP_ERROR_CHECK(esp_bluedroid_enable());
    }

    ESP_ERROR_CHECK(esp_ble_gatts_register_callback(handle_server_event));
    ESP_ERROR_CHECK(esp_ble_gap_register_callback(handle_advertising_event));
    ESP_ERROR_CHECK(esp_ble_gatts_app_register(APPLICATION_IDENTIFIER));
    ESP_ERROR_CHECK(esp_ble_gatt_set_local_mtu(185));

    bluetooth_active = true;
    ESP_LOGI(LOG_SOURCE, "Servidor Bluetooth VWRM_Central activo");
}

void bluetooth_server_pause(void) {
    if (!bluetooth_active) {
        return;
    }
    esp_ble_gap_stop_advertising();
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_ENABLED) {
        esp_bluedroid_disable();
        esp_bluedroid_deinit();
    }
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_ENABLED) {
        esp_bt_controller_disable();
        esp_bt_controller_deinit();
    }
    bluetooth_active = false;
    ESP_LOGI(LOG_SOURCE, "Servidor Bluetooth pausado para liberar RAM durante OTA");
}

void bluetooth_server_resume(void) {
    if (!bluetooth_active) {
        bluetooth_server_initialize();
    }
}
