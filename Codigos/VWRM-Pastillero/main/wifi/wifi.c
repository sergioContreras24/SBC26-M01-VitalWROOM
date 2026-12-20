#include <stdint.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "wifi.h"

#include "mailbox.h"
#include "pill_dispenser.h"
#include "storage.h"
#include "text.h"
#include "thingsboard.h"

#define MAXIMUM_CONNECTION_ATTEMPTS 4
#define NODE_IDENTIFIER "NODO_PASTILLERO"
#define MAIN_NETWORK_RETRY_DELAY_MS 30000
#define PENDING_INTAKE_RESTART_TIMEOUT_MS 300000
#define NTP_SERVER "pool.ntp.org"

#define TRANSMIT_POWER_QUARTER_DBM 34

#define AFTER_CONNECTION_STACK_SIZE 6144
#define AFTER_CONNECTION_PRIORITY 5
#define MAILBOX_POLL_STACK_SIZE 6144
#define MAILBOX_POLL_PRIORITY 4

static const char *TAG = "WIFI";

static uint8_t connection_attempts = 0;
static bool station_connected = false;
static bool using_backup_access_point = false;
static bool mailbox_poll_task_created = false;

static void configure_power_save(void)
{
#if CONFIG_WIFI_MODEM_SLEEP_ENABLED
#if CONFIG_WIFI_MODEM_SLEEP_MAXIMUM
    const wifi_ps_type_t mode = WIFI_PS_MAX_MODEM;
#else
    const wifi_ps_type_t mode = WIFI_PS_MIN_MODEM;
#endif
#else
    const wifi_ps_type_t mode = WIFI_PS_NONE;
#endif

    if (esp_wifi_set_ps(mode) == ESP_OK) {
        ESP_LOGI(TAG, "Ahorro de energia WiFi (modem sleep): %s", (mode == WIFI_PS_NONE) ? "desactivado" : "activado");
    } else {
        ESP_LOGE(TAG, "No se ha podido configurar el ahorro de energia WiFi");
    }
}

static void start_station(void)
{
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_max_tx_power(TRANSMIT_POWER_QUARTER_DBM);
    configure_power_save();
}

static void set_station_credentials(const char *ssid, const char *password)
{
    wifi_config_t configuration = {0};

    text_copy((char *)configuration.sta.ssid, sizeof(configuration.sta.ssid), ssid);
    text_copy((char *)configuration.sta.password, sizeof(configuration.sta.password), password);

    configuration.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    configuration.sta.pmf_cfg.capable = true;
    configuration.sta.pmf_cfg.required = false;

#if CONFIG_WIFI_MODEM_SLEEP_ENABLED && CONFIG_WIFI_MODEM_SLEEP_MAXIMUM
    configuration.sta.listen_interval = CONFIG_WIFI_LISTEN_INTERVAL;
#endif

    esp_wifi_set_config(WIFI_IF_STA, &configuration);
}

static bool read_main_network(char *ssid, char *password)
{
    return storage_read_credentials(ssid, password, NULL) && ssid[0] != '\0';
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

    return true;
}

void wifi_start_with_saved_configuration(void)
{
    char ssid[SSID_BUFFER_SIZE];
    char password[PASSWORD_BUFFER_SIZE];

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    if (read_main_network(ssid, password)) {
        ESP_LOGI(TAG, "Conectando a '%s'", ssid);
        using_backup_access_point = false;
        set_station_credentials(ssid, password);
    } else {
        ESP_LOGW(TAG, "No hay red WiFi configurada: se prueba el AP de respaldo del Nodo Central");
        using_backup_access_point = true;

        if (!set_backup_access_point_credentials()) {
            ESP_LOGE(TAG, "Tampoco hay AP de respaldo configurado: configura la red por Bluetooth");

            return;
        }
    }

    start_station();
}

static void connect_to_backup_access_point(void)
{
    ESP_LOGW(TAG, "WiFi principal caido");
    connection_attempts = 0;

    esp_wifi_disconnect();

    if (set_backup_access_point_credentials()) {
        using_backup_access_point = true;
    } else {
        ESP_LOGW(TAG, "No hay AP de respaldo configurado: se sigue intentando la red principal");
    }

    esp_wifi_connect();
}

static void connect_to_main_network(void)
{
    char ssid[SSID_BUFFER_SIZE];
    char password[PASSWORD_BUFFER_SIZE];

    if (!read_main_network(ssid, password)) {
        return;
    }

    using_backup_access_point = false;
    connection_attempts = 0;

    ESP_LOGI(TAG, "Volviendo a la red principal '%s'", ssid);
    esp_wifi_disconnect();
    set_station_credentials(ssid, password);
    esp_wifi_connect();
}

static void start_time_synchronization(void)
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

static bool check_mailbox(void)
{
    mailbox_result_t result = mailbox_synchronize(NODE_IDENTIFIER, store_credentials_from_central);

    ESP_LOGI(TAG, "Buzon del Central: %s", mailbox_result_to_text(result));

    if (result != MAILBOX_APPLIED) {
        return false;
    }

    for (int waited_ms = 0; !pill_dispenser_is_idle() && waited_ms < PENDING_INTAKE_RESTART_TIMEOUT_MS; waited_ms += 1000) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    ESP_LOGI(TAG, "Reiniciando para aplicar las credenciales nuevas...");
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();

    return true;
}

static void mailbox_poll_task(void *argument)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS((uint32_t)CONFIG_MAILBOX_POLL_INTERVAL_MIN * 60 * 1000));

        if (station_connected && !using_backup_access_point) {
            check_mailbox();
        }
    }
}

static void after_connection_task(void *argument)
{
    check_mailbox();

    if (using_backup_access_point) {
        ESP_LOGI(TAG, "Conectado al AP de respaldo del Central (sin internet)");

        vTaskDelay(pdMS_TO_TICKS(MAIN_NETWORK_RETRY_DELAY_MS));

        if (using_backup_access_point && station_connected) {
            connect_to_main_network();
        }
    } else {
        ESP_LOGI(TAG, "WiFi principal conectado. Iniciando Thingsboard...");
        start_time_synchronization();
        thingsboard_start();

        if (!mailbox_poll_task_created) {
            mailbox_poll_task_created = true;
            xTaskCreate(mailbox_poll_task, "mailbox_poll", MAILBOX_POLL_STACK_SIZE, NULL, MAILBOX_POLL_PRIORITY, NULL);
        }
    }

    vTaskDelete(NULL);
}

static void handle_station_disconnected(const wifi_event_sta_disconnected_t *event)
{
    ESP_LOGE(TAG, "Desconectado, motivo: %d", event->reason);
    station_connected = false;

    if (connection_attempts < MAXIMUM_CONNECTION_ATTEMPTS) {
        connection_attempts++;
        esp_wifi_connect();
    } else if (!using_backup_access_point) {
        connect_to_backup_access_point();
    } else {
        char ssid[SSID_BUFFER_SIZE];
        char password[PASSWORD_BUFFER_SIZE];

        if (read_main_network(ssid, password)) {
            connect_to_main_network();
        } else {
            connection_attempts = 0;
            esp_wifi_connect();
        }
    }
}

static void wifi_event_handler(void *argument, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            connection_attempts = 0;
            esp_wifi_connect();
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            handle_station_disconnected((const wifi_event_sta_disconnected_t *)event_data);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        connection_attempts = 0;
        station_connected = true;
        ESP_LOGI(TAG, "WiFi conectado y con IP");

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

bool wifi_is_connected(void)
{
    return station_connected;
}

bool wifi_is_connected_to_main_network(void)
{
    return station_connected && !using_backup_access_point;
}
