#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "esp_log.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_sntp.h"
#include "WiFi.h"
#include "spiffs.h"
#include "configuration.h"
#include "MQTT.h"
#include "provisioning.h"
#include "power_management.h"

#define MAXIMUM_RETRY_ATTEMPTS 5

static const char *LOG_SOURCE = "WIFI";
static uint8_t attempt_counter = 0;
static bool wireless_connected = false;

void wifi_init(void) {
    wifi_init_config_t wireless_settings = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&wireless_settings);
}

void wifi_configure_station_interface(void) {
    esp_wifi_set_mode(WIFI_MODE_STA);
}

void wifi_start(void) {
    esp_wifi_start();

    esp_wifi_set_max_tx_power(34);
    enable_wireless_power_saving();
}

void wifi_start_with_saved_configuration(void) {
    char SSID[MAXIMUM_NETWORK_NAME_LENGTH];
    char password[MAXIMUM_PASSWORD_LENGTH];

    if (read_wireless_configuration(SSID, password) && SSID[0] != '\0') {
        ESP_LOGI(LOG_SOURCE, "Conectando a '%s' (clave de %d caracteres)", SSID, (int)strlen(password));
        wifi_configure_station_interface();
        wifi_set_station_interface_credentials(SSID, password);
        wifi_start();
    } else {
        ESP_LOGW(LOG_SOURCE, "No hay red WiFi configurada: introduzcala por Bluetooth (VWRM_Voz)");
    }
}

void wifi_set_station_interface_credentials(const char *SSID, const char *password) {
    wifi_config_t station_settings = {0};
    strncpy((char *)station_settings.sta.ssid, SSID, sizeof(station_settings.sta.ssid) - 1);
    strncpy((char *)station_settings.sta.password, password, sizeof(station_settings.sta.password) - 1);
    esp_wifi_set_config(WIFI_IF_STA, &station_settings);
}

static void obtain_time(void) {
    if (esp_sntp_enabled()) {
        return;
    }

    ESP_LOGI(LOG_SOURCE, "Sincronizando la hora...");
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
}

void wifi_event_handler(void *callback_argument, esp_event_base_t event_base, int32_t event_id,
                        void *event_data) {
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            attempt_counter = 0;
            esp_wifi_connect();
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            wifi_event_sta_disconnected_t *disconnection = (wifi_event_sta_disconnected_t *)event_data;
            ESP_LOGE(LOG_SOURCE, "Desconectado, motivo: %d", disconnection->reason);
            wireless_connected = false;
            if (attempt_counter < MAXIMUM_RETRY_ATTEMPTS) {
                attempt_counter++;
            } else {
                ESP_LOGE(LOG_SOURCE, "No se ha podido conectar a WiFi, se sigue intentando");
                attempt_counter = 0;
            }
            esp_wifi_connect();
        }
    } else if (event_base == IP_EVENT) {
        if (event_id == IP_EVENT_STA_GOT_IP) {
            attempt_counter = 0;
            wireless_connected = true;
            ESP_LOGI(LOG_SOURCE, "WiFi conectado y con IP");
            obtain_time();

            provisioning_start_http();

            start_thingsboard();
        }
    }
}

void wifi_register_event_handler(void) {
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL);
}

bool wifi_get_connection_info(char *network_name_output, size_t buffer_capacity,
                              int8_t *signal_strength_output) {
    if (!wireless_connected) {
        if (network_name_output != NULL && buffer_capacity > 0) {
            strncpy(network_name_output, "Desconectado", buffer_capacity - 1);
            network_name_output[buffer_capacity - 1] = '\0';
        }
        if (signal_strength_output != NULL) {
            *signal_strength_output = 0;
        }
        return false;
    }

    wifi_ap_record_t access_point_information;
    if (esp_wifi_sta_get_ap_info(&access_point_information) == ESP_OK) {
        if (network_name_output != NULL && buffer_capacity > 0) {
            strncpy(network_name_output, (const char *)access_point_information.ssid, buffer_capacity - 1);
            network_name_output[buffer_capacity - 1] = '\0';
        }
        if (signal_strength_output != NULL) {
            *signal_strength_output = access_point_information.rssi;
        }
        return true;
    }

    return false;
}
