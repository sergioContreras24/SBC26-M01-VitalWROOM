#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "OTA.h"
#include "oled.h"
#include "voice_update_status.h"
#include "power_management.h"

#define VALIDATION_DELAY_MICROSECONDS (20 * 1000 * 1000)

static const char *LOG_SOURCE = "OTA";

extern const uint8_t server_certificate_start[] asm("_binary_ca_cert_pem_start");
extern const uint8_t server_certificate_end[] asm("_binary_ca_cert_pem_end");

bool firmware_installation_in_progress = false;

static char firmware_download_address[MAXIMUM_FIRMWARE_ADDRESS_LENGTH];
static char pending_firmware_address[MAXIMUM_FIRMWARE_ADDRESS_LENGTH];
static esp_timer_handle_t validation_timer = NULL;
static esp_timer_handle_t retry_timer = NULL;

#define RETRY_DELAY_MICROSECONDS (30 * 1000 * 1000)

void perform_ota_update(const char *firmware_address);

static void validation_timer_callback(void *callback_argument) {
    ESP_LOGI(LOG_SOURCE, "Firmware nuevo funcionando correctamente, se confirma");
    esp_ota_mark_app_valid_cancel_rollback();
}

void configure_ota(void) {
    const esp_partition_t *application_partition = esp_ota_get_running_partition();
    esp_ota_img_states_t state;

    if (esp_ota_get_state_partition(application_partition, &state) != ESP_OK ||
        state != ESP_OTA_IMG_PENDING_VERIFY) {

        return;
    }

    ESP_LOGW(LOG_SOURCE, "Firmware nuevo pendiente de confirmar, se validara en 20 s");

    esp_timer_create_args_t timer_settings = {
        .callback = validation_timer_callback,
        .name = "validacion_ota",
    };

    if (esp_timer_create(&timer_settings, &validation_timer) == ESP_OK) {
        esp_timer_start_once(validation_timer, VALIDATION_DELAY_MICROSECONDS);
    }
}

void apply_firmware_version_features(void) {
    ESP_LOGI(LOG_SOURCE, "===== Firmware version %s =====", FIRMWARE_VERSION);
}

static void firmware_installation_task(void *callback_argument) {
    ESP_LOGI(LOG_SOURCE, "Iniciando descarga desde %s", firmware_download_address);

    display_show_message("ACTUALIZANDO", "Descargando", "firmware...", "No apague");
    prevent_sleep(true);

    esp_http_client_config_t web_server_settings = {
        .url = firmware_download_address,
        .timeout_ms = 15000,
        .keep_alive_enable = true,
        .cert_pem = (const char *)server_certificate_start,
        .buffer_size = 4096,
        .buffer_size_tx = 1024,
    };

    esp_https_ota_config_t update_settings = {
        .http_config = &web_server_settings,
        .bulk_flash_erase = true,
    };

    esp_err_t operation_outcome = esp_https_ota(&update_settings);

    if (operation_outcome == ESP_OK) {
        ESP_LOGI(LOG_SOURCE, "OTA completada, reiniciando...");
        display_show_message("ACTUALIZADO", "Reiniciando...", NULL, NULL);
        vTaskDelay(1500 / portTICK_PERIOD_MS);
        esp_restart();
    }

    prevent_sleep(false);
    ESP_LOGE(LOG_SOURCE, "Error en la OTA (%s), se mantiene el firmware actual",
             esp_err_to_name(operation_outcome));
    display_show_message("ERROR OTA", "Se mantiene la", "version actual", NULL);
    vTaskDelay(3000 / portTICK_PERIOD_MS);

    firmware_installation_in_progress = false;
    vTaskDelete(NULL);
}

static void retry_callback(void *callback_argument) {
    perform_ota_update(pending_firmware_address);
}

void perform_ota_update(const char *firmware_address) {
    if (firmware_address == NULL || strlen(firmware_address) >= MAXIMUM_FIRMWARE_ADDRESS_LENGTH) {
        ESP_LOGE(LOG_SOURCE, "URL de firmware no valida");

        return;
    }

    if (firmware_installation_in_progress) {

        return;
    }

    if (!voice_can_install_firmware_update()) {
        ESP_LOGW(LOG_SOURCE, "Hay una toma pendiente, la OTA se aplaza");

        if (firmware_address != pending_firmware_address) {
            strcpy(pending_firmware_address, firmware_address);
        }
        if (retry_timer == NULL) {
            const esp_timer_create_args_t task_parameters = {.callback = retry_callback,
                                                             .name = "reintento_ota"};
            esp_timer_create(&task_parameters, &retry_timer);
        }
        if (retry_timer != NULL && !esp_timer_is_active(retry_timer)) {
            esp_timer_start_once(retry_timer, RETRY_DELAY_MICROSECONDS);
        }

        return;
    }

    strcpy(firmware_download_address, firmware_address);
    firmware_installation_in_progress = true;

    if (xTaskCreate(firmware_installation_task, "OTA", 8192, NULL, 5, NULL) != pdPASS) {
        firmware_installation_in_progress = false;
        ESP_LOGE(LOG_SOURCE, "No se ha podido crear la tarea de OTA");
    }
}

void process_firmware_shared_attributes(const char *json_data) {
    cJSON *json_document = cJSON_Parse(json_data);

    if (json_document == NULL) {

        return;
    }

    cJSON *attributes = cJSON_GetObjectItem(json_document, "shared");
    if (attributes == NULL) {
        attributes = json_document;
    }

    cJSON *version = cJSON_GetObjectItem(attributes, "targetFwVer");
    cJSON *address = cJSON_GetObjectItem(attributes, "targetFwUrl");

    if (cJSON_IsString(version) && cJSON_IsString(address)) {
        if (strcmp(FIRMWARE_VERSION, version->valuestring) != 0) {
            ESP_LOGI(LOG_SOURCE, "Nueva version detectada (actual: %s, objetivo: %s)", FIRMWARE_VERSION,
                     version->valuestring);
            perform_ota_update(address->valuestring);
        } else {
            ESP_LOGI(LOG_SOURCE, "Version actualizada (%s), no hace falta OTA", FIRMWARE_VERSION);
        }
    }

    cJSON_Delete(json_document);
}
