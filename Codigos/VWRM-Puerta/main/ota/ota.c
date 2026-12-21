#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "ota.h"

#define DOWNLOAD_TIMEOUT_MS 15000
#define HTTP_RECEIVE_BUFFER_SIZE 4096
#define HTTP_SEND_BUFFER_SIZE 1024
#define DOWNLOAD_ATTEMPTS 2
#define RESTART_DELAY_MS 500

static const char *TAG = "OTA";

extern const uint8_t server_certificate_pem_start[] asm("_binary_ca_cert_pem_start");

static volatile bool update_in_progress = false;

void ota_confirm_running_firmware(void)
{
    const esp_partition_t *running_partition = esp_ota_get_running_partition();
    esp_ota_img_states_t image_state;

    if (esp_ota_get_state_partition(running_partition, &image_state) == ESP_OK && image_state == ESP_OTA_IMG_PENDING_VERIFY) {
        ESP_LOGI(TAG, "Todo perfecto. Confirmando operabilidad del nuevo firmware...");
        esp_ota_mark_app_valid_cancel_rollback();
    }
}

void ota_log_firmware_version(void)
{
    ESP_LOGI(TAG, "====== Ejecutando Firmware version: %s =====", FIRMWARE_VERSION);
}

bool ota_is_in_progress(void)
{
    return update_in_progress;
}

static esp_err_t download_and_install(const char *download_url)
{
    esp_err_t result = ESP_FAIL;

    for (int attempt = 0; attempt < DOWNLOAD_ATTEMPTS; attempt++) {
        esp_http_client_config_t http_configuration = {
            .url = download_url,
            .timeout_ms = DOWNLOAD_TIMEOUT_MS,
            .buffer_size = HTTP_RECEIVE_BUFFER_SIZE,
            .buffer_size_tx = HTTP_SEND_BUFFER_SIZE,
        };

        if (attempt == 0) {
            http_configuration.cert_pem = (const char *)server_certificate_pem_start;
        } else {
            ESP_LOGW(TAG, "Certificado fijado rechazado; reintentando con el paquete de CAs...");
            http_configuration.crt_bundle_attach = esp_crt_bundle_attach;
        }

        esp_https_ota_config_t ota_configuration = {
            .http_config = &http_configuration,
            .bulk_flash_erase = false,
        };

        result = esp_https_ota(&ota_configuration);

        if (result == ESP_OK) {
            break;
        }
    }

    return result;
}

static void perform_update(const char *download_url)
{
    if (update_in_progress) {
        return;
    }

    update_in_progress = true;
    ESP_LOGI(TAG, "Iniciando descarga (Modo Seguro) desde %s", download_url);

    esp_err_t result = download_and_install(download_url);

    if (result == ESP_OK) {
        ESP_LOGI(TAG, "Actualizacion OTA completada. Reiniciando...");
        vTaskDelay(pdMS_TO_TICKS(RESTART_DELAY_MS));
        esp_restart();
    }

    ESP_LOGE(TAG, "Error en la actualizacion OTA (%s). Se mantiene el firmware actual.", esp_err_to_name(result));
    update_in_progress = false;
}

void ota_process_shared_attributes(const char *json_text)
{
    cJSON *root = cJSON_Parse(json_text);

    if (root == NULL) {
        return;
    }

    cJSON *attributes = cJSON_GetObjectItem(root, "shared");

    if (attributes == NULL) {
        attributes = root;
    }

    cJSON *target_version = cJSON_GetObjectItem(attributes, "targetFwVer_puerta");
    cJSON *target_url = cJSON_GetObjectItem(attributes, "targetFwUrl_puerta");

    if (cJSON_IsString(target_version) && cJSON_IsString(target_url)) {
        if (strlen(target_url->valuestring) > 0 && strcmp(FIRMWARE_VERSION, target_version->valuestring) != 0) {
            ESP_LOGI(TAG, "Nueva version detectada (Actual: %s -> Objetivo: %s).", FIRMWARE_VERSION, target_version->valuestring);
            perform_update(target_url->valuestring);
        } else {
            ESP_LOGI(TAG, "Version actualizada (%s). No requiere actualizacion OTA.", FIRMWARE_VERSION);
        }
    }

    cJSON_Delete(root);
}
