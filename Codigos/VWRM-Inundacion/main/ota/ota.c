#include "ota.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_ota_ops.h"
#include "esp_https_ota.h"
#include "esp_partition.h"
#include "cJSON.h"
#include <stdint.h>
#include <string.h>
#include "esp_crt_bundle.h"

static const char *LOG_SOURCE = "OTA";

extern const uint8_t server_certificate_start[] asm("_binary_ca_cert_pem_start");
static bool update_in_progress = false;

void ota_confirm_running_firmware(void)
{
    const esp_partition_t *running_partition = esp_ota_get_running_partition();
    esp_ota_img_states_t image_state;

    if (esp_ota_get_state_partition(running_partition, &image_state) == ESP_OK) {
        if (image_state == ESP_OTA_IMG_PENDING_VERIFY) {
            ESP_LOGI(LOG_SOURCE, "Todo perfecto. Confirmando operabilidad del nuevo firmware...");
            esp_ota_mark_app_valid_cancel_rollback();
        }
    }
}

static void start_update(const char *download_url)
{
    update_in_progress = true;
    ESP_LOGI(LOG_SOURCE, "Iniciando descarga (Modo Seguro) desde %s", download_url);

    esp_http_client_config_t http_configuration = {
        .url = download_url, .timeout_ms = 10000, .crt_bundle_attach = esp_crt_bundle_attach};

    esp_https_ota_config_t ota_configuration = {.http_config = &http_configuration, .bulk_flash_erase = true};

    esp_err_t update_result = esp_https_ota(&ota_configuration);

    if (update_result == ESP_OK) {
        ESP_LOGI(LOG_SOURCE, "Actualizacion OTA completada. Reiniciando...");
        esp_restart();
    } else {
        ESP_LOGE(LOG_SOURCE, "Error en la actualizacion OTA. Abortando. Rollback en el proximo reinicio.");
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }
}

void ota_process_shared_attributes(const char *json_text)
{
    cJSON *json_root = cJSON_Parse(json_text);
    if (json_root == NULL) {
        return;
    }

    cJSON *shared_attributes = cJSON_GetObjectItem(json_root, "shared");
    if (!shared_attributes) {
        shared_attributes = json_root;
    }

    cJSON *firmware_version_item = cJSON_GetObjectItem(shared_attributes, "targetFwVer");
    cJSON *firmware_address_item = cJSON_GetObjectItem(shared_attributes, "targetFwUrl");

    if (firmware_version_item && firmware_address_item && cJSON_IsString(firmware_version_item) &&
        cJSON_IsString(firmware_address_item)) {
        if (strlen(firmware_address_item->valuestring) > 0 && strcmp(FIRMWARE_VERSION, firmware_version_item->valuestring) != 0) {
            ESP_LOGI(LOG_SOURCE, "Nueva version detectada (Actual: %s -> Objetivo: %s).", FIRMWARE_VERSION,
                     firmware_version_item->valuestring);
            start_update(firmware_address_item->valuestring);
        } else {
            ESP_LOGI(LOG_SOURCE, "Version actualizada (%s). No requiere actualizacion OTA.", FIRMWARE_VERSION);
        }
    }

    cJSON_Delete(json_root);
}

void ota_log_firmware_version(void)
{
    ESP_LOGI(LOG_SOURCE, "====== Ejecutando Firmware version: %s =====", FIRMWARE_VERSION);
}

bool ota_is_in_progress(void)
{
    return update_in_progress;
}
