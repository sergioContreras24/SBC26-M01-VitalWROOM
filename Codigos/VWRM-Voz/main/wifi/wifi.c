#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "wifi.h"

#include "mailbox.h"
#include "power_management.h"
#include "storage.h"
#include "text.h"
#include "thingsboard.h"

#define NODE_IDENTIFIER "NODO_VOZ"
#define MAXIMUM_CONNECTION_ATTEMPTS 5
#define MAXIMUM_TRANSMISSION_POWER 34
#define NTP_SERVER "pool.ntp.org"
#define AFTER_CONNECTION_STACK_SIZE 6144
#define AFTER_CONNECTION_PRIORITY 5
#define BACKUP_ACCESS_POINT_STAY_MS 10000
#define RESTART_DELAY_MS 500
#define MILLISECONDS_PER_MINUTE 60000

static const char *TAG = "WIFI_VOZ";

static uint8_t connection_attempts = 0;
static bool using_backup_access_point = false;
static bool after_connection_task_running = false;
static bool wireless_connected = false;

static void set_station_credentials(const char *ssid, const char *password)
{
    wifi_config_t configuration = {0};

    text_copy((char *)configuration.sta.ssid, sizeof(configuration.sta.ssid), ssid);
    text_copy((char *)configuration.sta.password, sizeof(configuration.sta.password), password);

    configuration.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    configuration.sta.pmf_cfg.capable = true;
    configuration.sta.pmf_cfg.required = false;

    esp_wifi_set_config(WIFI_IF_STA, &configuration);
}

static bool set_main_network_credentials(void)
{
    char ssid[SSID_BUFFER_SIZE];
    char password[PASSWORD_BUFFER_SIZE];

    if (!storage_read_credentials(ssid, password, NULL) || ssid[0] == '\0') {
        return false;
    }

    ESP_LOGI(TAG, "Conectando a la red WiFi principal '%s'", ssid);
    set_station_credentials(ssid, password);
    using_backup_access_point = false;
    connection_attempts = 0;

    return true;
}

static bool set_backup_access_point_credentials(void)
{
    char ssid[SSID_BUFFER_SIZE];
    char password[PASSWORD_BUFFER_SIZE];

    if (!mailbox_get_backup_access_point(ssid, sizeof(ssid), password, sizeof(password))) {
        return false;
    }

    ESP_LOGW(TAG, "Conectando al Access Point de respaldo del Nodo Central (%s)...", ssid);
    set_station_credentials(ssid, password);
    using_backup_access_point = true;
    connection_attempts = 0;

    return true;
}

void wifi_start_with_saved_configuration(void)
{
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    if (set_main_network_credentials() || set_backup_access_point_credentials()) {
        ESP_ERROR_CHECK(esp_wifi_start());
        esp_wifi_set_max_tx_power(MAXIMUM_TRANSMISSION_POWER);
        power_management_enable_wifi_saving();
    } else {
        ESP_LOGW(TAG, "No hay red utilizable: configure el nodo por Bluetooth (PIN;SSID;PASSWORD;TOKEN o PIN;AP;ssid;clave)");
    }
}

static void obtain_time(void)
{
    if (esp_sntp_enabled()) {
        return;
    }

    ESP_LOGI(TAG, "Sincronizando la hora...");
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, NTP_SERVER);
    esp_sntp_init();
}

static bool store_credentials_from_central(const char *ssid, const char *password, const char *token)
{
    char current_ssid[SSID_BUFFER_SIZE] = {0};
    char current_password[PASSWORD_BUFFER_SIZE] = {0};

    if (ssid == NULL || ssid[0] == '\0') {
        if (!storage_read_credentials(current_ssid, current_password, NULL)) {
            return false;
        }

        return storage_write_credentials(current_ssid, current_password, token);
    }

    return storage_write_credentials(ssid, password, token);
}

static void synchronize_mailbox(void)
{
    mailbox_result_t result = mailbox_synchronize(NODE_IDENTIFIER, store_credentials_from_central);

    ESP_LOGI(TAG, "Buzon del Central: %s", mailbox_result_to_text(result));

    if (result == MAILBOX_APPLIED) {
        vTaskDelay(pdMS_TO_TICKS(RESTART_DELAY_MS));
        esp_restart();
    }
}

static void after_connection_task(void *argument)
{
    synchronize_mailbox();

    if (using_backup_access_point) {
        vTaskDelay(pdMS_TO_TICKS(BACKUP_ACCESS_POINT_STAY_MS));

        if (set_main_network_credentials()) {
            esp_wifi_disconnect();
        }

        after_connection_task_running = false;
        vTaskDelete(NULL);
    }

    obtain_time();
    thingsboard_start();

    while (true) {
        vTaskDelay(pdMS_TO_TICKS((uint32_t)CONFIG_MAILBOX_POLL_INTERVAL_MIN * MILLISECONDS_PER_MINUTE));
        synchronize_mailbox();

        if (using_backup_access_point && set_main_network_credentials()) {
            esp_wifi_disconnect();
        }
    }
}

static void wifi_event_handler(void *argument, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        connection_attempts = 0;
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disconnection = event_data;

        wireless_connected = false;

        ESP_LOGE(TAG, "Desconectado, motivo: %d", disconnection->reason);

        if (connection_attempts < MAXIMUM_CONNECTION_ATTEMPTS) {
            connection_attempts++;
        } else if (!using_backup_access_point && set_backup_access_point_credentials()) {
            esp_wifi_disconnect();
        } else if (using_backup_access_point && set_main_network_credentials()) {
            esp_wifi_disconnect();
        } else {
            ESP_LOGE(TAG, "No se ha podido conectar a WiFi, se sigue intentando");
            connection_attempts = 0;
        }

        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        connection_attempts = 0;
        wireless_connected = true;
        ESP_LOGI(TAG, "WiFi conectado y con IP");

        if (!after_connection_task_running) {
            after_connection_task_running = true;
            xTaskCreate(after_connection_task, "after_connection", AFTER_CONNECTION_STACK_SIZE, NULL, AFTER_CONNECTION_PRIORITY,
                        NULL);
        }
    }
}

void wifi_initialize(void)
{
    wifi_init_config_t configuration = WIFI_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_wifi_init(&configuration));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));
}

bool wifi_get_connection_info(char *network_name_output, size_t buffer_capacity, int8_t *signal_strength_output)
{
    wifi_ap_record_t access_point_information;

    if (network_name_output != NULL && buffer_capacity > 0) {
        text_copy(network_name_output, buffer_capacity, "Desconectado");
    }

    if (signal_strength_output != NULL) {
        *signal_strength_output = 0;
    }

    if (!wireless_connected || esp_wifi_sta_get_ap_info(&access_point_information) != ESP_OK) {
        return false;
    }

    if (network_name_output != NULL && buffer_capacity > 0) {
        text_copy(network_name_output, buffer_capacity, (const char *)access_point_information.ssid);
    }

    if (signal_strength_output != NULL) {
        *signal_strength_output = access_point_information.rssi;
    }

    return true;
}
