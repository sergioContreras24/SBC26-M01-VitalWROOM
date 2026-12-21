#include <stdint.h>
#include <string.h>
#include <time.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_sntp.h"
#include "esp_sleep.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "WiFi.h"
#include "spiffs.h"
#include "MQTT.h"
#include "provisioning.h"
#include "flood_detector.h"

#define MAXIMUM_RETRY_ATTEMPTS 5
#define BACKUP_WIFI_NAMESPACE "backup_wifi"
#define BACKUP_WIFI_KEY "credentials"

typedef struct {
    char ssid[MAXIMUM_NETWORK_NAME_LENGTH];
    char password[MAXIMUM_PASSWORD_LENGTH];
} backup_credentials_t;

static const char *LOG_SOURCE = "WIFI";
static uint8_t attempt_counter;
static bool backup_network;

void wifi_init(void) {
    provisioning_init();

    wifi_init_config_t wireless_settings = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wireless_settings));
}

static void wifi_start(void) {
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_max_tx_power(78);
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
}

static bool wifi_set_station_interface_credentials(const char *ssid, const char *password) {
    wifi_config_t station_settings = {0};
    memcpy(station_settings.sta.ssid, ssid, strnlen(ssid, sizeof(station_settings.sta.ssid)));
    memcpy(station_settings.sta.password, password, strnlen(password, sizeof(station_settings.sta.password)));
    esp_err_t operation_outcome = esp_wifi_set_config(WIFI_IF_STA, &station_settings);
    if (operation_outcome != ESP_OK) {
        ESP_LOGW(LOG_SOURCE, "WiFi no pudo aplicar la configuracion (%s)",
                 esp_err_to_name(operation_outcome));
    }
    return operation_outcome == ESP_OK;
}

bool wifi_store_backup_access_point(const char *ssid, const char *password) {
    backup_credentials_t credentials = {0};
    if (ssid[0] == '\0') {
        ssid = CONFIG_VWRM_BACKUP_AP_SSID;
    }
    size_t ssid_length = strlen(ssid);
    size_t password_length = strlen(password);
    if (ssid_length == 0 || ssid_length >= sizeof(credentials.ssid) ||
        password_length < 8 || password_length > 63) {
        return false;
    }

    memcpy(credentials.ssid, ssid, ssid_length);
    memcpy(credentials.password, password, password_length);

    nvs_handle_t handle;
    if (nvs_open(BACKUP_WIFI_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    esp_err_t result = nvs_set_blob(handle, BACKUP_WIFI_KEY, &credentials, sizeof(credentials));
    if (result == ESP_OK) {
        result = nvs_commit(handle);
    }
    nvs_close(handle);
    return result == ESP_OK;
}

static bool configure_backup_access_point(void) {
    nvs_handle_t handle;
    if (nvs_open(BACKUP_WIFI_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    backup_credentials_t credentials = {0};
    size_t length = sizeof(credentials);
    esp_err_t result = nvs_get_blob(handle, BACKUP_WIFI_KEY, &credentials, &length);
    nvs_close(handle);

    if (result != ESP_OK || length != sizeof(credentials) || credentials.ssid[0] == '\0' ||
        strnlen(credentials.ssid, sizeof(credentials.ssid)) == sizeof(credentials.ssid)) {
        return false;
    }
    size_t password_length = strnlen(credentials.password, sizeof(credentials.password));
    if (password_length < 8 || password_length > 63 ||
        !wifi_set_station_interface_credentials(credentials.ssid, credentials.password)) {
        return false;
    }

    backup_network = true;
    attempt_counter = 0;
    ESP_LOGW(LOG_SOURCE, "Conectando al acceso de respaldo");
    return true;
}

void wifi_start_with_saved_configuration(void) {
    char ssid[MAXIMUM_NETWORK_NAME_LENGTH];
    char password[MAXIMUM_PASSWORD_LENGTH];

    backup_network = false;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    if (read_wireless_configuration(ssid, password) && ssid[0] != '\0' &&
        wifi_set_station_interface_credentials(ssid, password)) {
        ESP_LOGI(LOG_SOURCE, "Conectando a '%s'", ssid);
        wifi_start();
    } else if (configure_backup_access_point()) {
        wifi_start();
    } else {
        ESP_LOGW(LOG_SOURCE, "Introduzca las credenciales por Bluetooth (VWRM_Inundacion)");
        if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED) {
            enter_flood_deep_sleep();
        }
    }
}

static void obtain_time(void) {
    if (esp_sntp_enabled() || time(NULL) >= 1704067200) {
        return;
    }

    ESP_LOGI(LOG_SOURCE, "Sincronizando la hora en segundo plano");
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
}

static void wifi_event_handler(void *callback_argument, esp_event_base_t event_base, int32_t event_id,
                               void *event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        attempt_counter = 0;
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disconnection = event_data;
        ESP_LOGW(LOG_SOURCE, "Desconectado, motivo: %d", disconnection->reason);

        if (attempt_counter < MAXIMUM_RETRY_ATTEMPTS) {
            attempt_counter++;
            esp_wifi_connect();
        } else if (!backup_network && configure_backup_access_point()) {
            esp_wifi_connect();
        } else {
            ESP_LOGW(LOG_SOURCE, "WiFi no disponible. Entrando en reposo");
            enter_flood_deep_sleep();
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        attempt_counter = 0;
        const ip_event_got_ip_t *address_event = event_data;
        ESP_LOGI(LOG_SOURCE, "Wi-Fi connected, IPv4 " IPSTR ", gateway " IPSTR,
                 IP2STR(&address_event->ip_info.ip), IP2STR(&address_event->ip_info.gw));
        provisioning_start_http();

        if (backup_network) {
            vTaskDelay(pdMS_TO_TICKS(5000));
            enter_flood_deep_sleep();
        } else {
            obtain_time();
            start_thingsboard();
        }
    }
}

void wifi_register_event_handler(void) {
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));
}
