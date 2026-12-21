#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sleep.h"
#include "esp_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "wifi.h"

#include "flood_detector.h"
#include "mailbox.h"
#include "storage.h"
#include "text.h"
#include "thingsboard.h"

#define NODE_IDENTIFIER "NODO_INUNDACION"
#define MAXIMUM_CONNECTION_ATTEMPTS 5
#define TRANSMIT_POWER_QUARTER_DBM 78
#define NTP_SERVER "pool.ntp.org"
#define VALID_TIME_THRESHOLD 1704067200
#define AFTER_CONNECTION_STACK_SIZE 6144
#define AFTER_CONNECTION_PRIORITY 5
#define BACKUP_ACCESS_POINT_STAY_MS 5000
#define RESTART_DELAY_MS 500

static const char *TAG = "WIFI_INUNDACION";

static uint8_t connection_attempts = 0;
static bool using_backup_access_point = false;

static void start_station(void)
{
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_max_tx_power(TRANSMIT_POWER_QUARTER_DBM);
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
}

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
    char ssid[SSID_BUFFER_SIZE];
    char password[PASSWORD_BUFFER_SIZE];

    using_backup_access_point = false;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    if (storage_read_credentials(ssid, password, NULL) && ssid[0] != '\0') {
        ESP_LOGI(TAG, "Conectando a '%s'", ssid);
        set_station_credentials(ssid, password);
        start_station();
    } else if (set_backup_access_point_credentials()) {
        start_station();
    } else {
        ESP_LOGW(TAG, "No hay red utilizable: configure el nodo por Bluetooth (PIN;SSID;PASSWORD;TOKEN o PIN;AP;ssid;clave)");

        if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED) {
            flood_detector_enter_deep_sleep();
        }
    }
}

static void obtain_time(void)
{
    if (esp_sntp_enabled() || time(NULL) >= VALID_TIME_THRESHOLD) {
        return;
    }

    ESP_LOGI(TAG, "Sincronizando la hora en segundo plano");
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

static void after_connection_task(void *argument)
{
    mailbox_result_t result = mailbox_synchronize(NODE_IDENTIFIER, store_credentials_from_central);

    ESP_LOGI(TAG, "Buzon del Central: %s", mailbox_result_to_text(result));

    if (result == MAILBOX_APPLIED) {
        vTaskDelay(pdMS_TO_TICKS(RESTART_DELAY_MS));
        esp_restart();
    }

    if (using_backup_access_point) {
        vTaskDelay(pdMS_TO_TICKS(BACKUP_ACCESS_POINT_STAY_MS));
        flood_detector_enter_deep_sleep();
    } else {
        obtain_time();
        thingsboard_start();
    }

    vTaskDelete(NULL);
}

static void wifi_event_handler(void *argument, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        connection_attempts = 0;
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disconnection = event_data;

        ESP_LOGW(TAG, "Desconectado, motivo: %d", disconnection->reason);

        if (connection_attempts < MAXIMUM_CONNECTION_ATTEMPTS) {
            connection_attempts++;
            esp_wifi_connect();
        } else if (!using_backup_access_point && set_backup_access_point_credentials()) {
            esp_wifi_disconnect();
            esp_wifi_connect();
        } else {
            ESP_LOGW(TAG, "WiFi no disponible. Entrando en reposo");
            flood_detector_enter_deep_sleep();
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *address_event = event_data;

        connection_attempts = 0;
        ESP_LOGI(TAG, "WiFi conectado, IPv4 " IPSTR ", puerta de enlace " IPSTR, IP2STR(&address_event->ip_info.ip),
                 IP2STR(&address_event->ip_info.gw));

        xTaskCreate(after_connection_task, "after_connection", AFTER_CONNECTION_STACK_SIZE, NULL, AFTER_CONNECTION_PRIORITY,
                    NULL);
    }
}

void wifi_initialize(void)
{
    wifi_init_config_t configuration = WIFI_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_wifi_init(&configuration));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));
}
