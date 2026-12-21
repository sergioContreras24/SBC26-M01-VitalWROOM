#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "wifi.h"

#include "clock.h"
#include "door.h"
#include "mailbox.h"
#include "storage.h"
#include "text.h"
#include "thingsboard.h"

#define NODE_IDENTIFIER "NODO_PUERTA"
#define MAXIMUM_CONNECTION_ATTEMPTS 4
#define MAXIMUM_TRANSMISSION_POWER 34
#define SNTP_SERVER "pool.ntp.org"
#define SNTP_MAXIMUM_RETRIES 10
#define SNTP_RETRY_DELAY_MS 1000
#define AFTER_CONNECTION_STACK_SIZE 6144
#define SLEEP_TASK_STACK_SIZE 3072
#define TASK_PRIORITY 5
#define RESTART_DELAY_MS 500
#define PROVISIONING_WINDOW_MS (120 * 1000)

static const char *TAG = "WIFI_PUERTA";

static uint8_t connection_attempts = 0;
static bool using_backup_access_point = false;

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

static void sleep_task(void *argument)
{
    door_enter_deep_sleep();
    vTaskDelete(NULL);
}

static void schedule_deep_sleep(void)
{
    xTaskCreate(sleep_task, "door_sleep", SLEEP_TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}

static void provisioning_window_task(void *argument)
{
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED) {
        vTaskDelay(pdMS_TO_TICKS(PROVISIONING_WINDOW_MS));
    }

    door_enter_deep_sleep();
    vTaskDelete(NULL);
}

static void wait_for_provisioning_and_sleep(void)
{
    ESP_LOGW(TAG, "No hay red utilizable ni clave del AP de respaldo. Configure el nodo por Bluetooth (PIN;SSID;PASSWORD;TOKEN o "
                  "PIN;AP;ssid;clave)");
    xTaskCreate(provisioning_window_task, "provisioning", SLEEP_TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}

static bool connect_to_backup_access_point(bool already_started)
{
    char ssid[SSID_BUFFER_SIZE];
    char password[PASSWORD_BUFFER_SIZE];

    if (!mailbox_get_backup_access_point(ssid, sizeof(ssid), password, sizeof(password))) {
        return false;
    }

    using_backup_access_point = true;
    connection_attempts = 0;

    if (already_started) {
        ESP_LOGW(TAG, "WiFi principal caido. Conectando al Access Point de respaldo (%s)...", ssid);
        esp_wifi_disconnect();
        set_station_credentials(ssid, password);
        esp_wifi_connect();
    } else {
        set_station_credentials(ssid, password);
        esp_wifi_start();
        esp_wifi_set_max_tx_power(MAXIMUM_TRANSMISSION_POWER);
    }

    return true;
}

void wifi_start_with_saved_configuration(void)
{
    char ssid[SSID_BUFFER_SIZE];
    char password[PASSWORD_BUFFER_SIZE];

    using_backup_access_point = false;

    if (storage_read_credentials(ssid, password, NULL) && ssid[0] != '\0') {
        ESP_LOGI(TAG, "Intentando conectar a la red WiFi principal: '%s'", ssid);

        esp_wifi_set_mode(WIFI_MODE_STA);
        set_station_credentials(ssid, password);
        esp_wifi_start();
        esp_wifi_set_max_tx_power(MAXIMUM_TRANSMISSION_POWER);

        return;
    }

    ESP_LOGW(TAG, "No hay red WiFi configurada. Pasando al Access Point de respaldo...");
    esp_wifi_set_mode(WIFI_MODE_STA);

    if (!connect_to_backup_access_point(false)) {
        wait_for_provisioning_and_sleep();
    }
}

static void obtain_time_if_needed(void)
{
    struct tm local_time;

    if (clock_get_local_time(&local_time)) {
        ESP_LOGI(TAG, "Hora RTC valida (%02d:%02d), omitiendo sincronizacion SNTP", local_time.tm_hour, local_time.tm_min);

        return;
    }

    ESP_LOGI(TAG, "Sincronizando hora por SNTP...");

    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, SNTP_SERVER);
    esp_sntp_init();

    for (int retry = 0; sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && retry < SNTP_MAXIMUM_RETRIES; retry++) {
        vTaskDelay(pdMS_TO_TICKS(SNTP_RETRY_DELAY_MS));
    }

    ESP_LOGI(TAG, "Sincronizacion SNTP finalizada");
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
        door_enter_deep_sleep();
    } else {
        ESP_LOGI(TAG, "WiFi principal conectado. Iniciando ThingsBoard...");
        obtain_time_if_needed();
        thingsboard_start();
    }

    vTaskDelete(NULL);
}

static void wifi_event_handler(void *argument, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        wifi_mode_t current_mode;

        esp_wifi_get_mode(&current_mode);

        if (current_mode == WIFI_MODE_STA) {
            connection_attempts = 0;
            esp_wifi_connect();
        }
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *disconnection = (wifi_event_sta_disconnected_t *)event_data;

        ESP_LOGW(TAG, "Desconectado del WiFi (Motivo: %d). Reintento %d/%d...", disconnection->reason, connection_attempts + 1,
                 MAXIMUM_CONNECTION_ATTEMPTS);

        if (connection_attempts < MAXIMUM_CONNECTION_ATTEMPTS) {
            connection_attempts++;
            esp_wifi_connect();
        } else if (!using_backup_access_point) {
            if (!connect_to_backup_access_point(true)) {
                wait_for_provisioning_and_sleep();
            }
        } else {
            ESP_LOGW(TAG, "Tampoco se pudo conectar al AP de respaldo. Volviendo a Deep Sleep...");
            schedule_deep_sleep();
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        connection_attempts = 0;
        xTaskCreate(after_connection_task, "after_connection", AFTER_CONNECTION_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
    }
}

void wifi_initialize(void)
{
    wifi_init_config_t configuration = WIFI_INIT_CONFIG_DEFAULT();

    esp_wifi_init(&configuration);

    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL);
}
