#include <stdint.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_https_ota.h"
#include "cJSON.h"
#include "BLE.h"
#include "OTA.h"

static const char *LOG_SOURCE = "ACTUALIZACION_CENTRAL";

extern const uint8_t server_certificate_start[] asm("_binary_ca_cert_pem_start");
extern const uint8_t server_certificate_end[] asm("_binary_ca_cert_pem_end");

bool firmware_update_in_progress = false;
static char pending_download_address[256] = {0};

void firmware_update_check_rollback(void) {
    const esp_partition_t *running_partition = esp_ota_get_running_partition();
    esp_ota_img_states_t image_state;

    if (esp_ota_get_state_partition(running_partition, &image_state) == ESP_OK) {
        if (image_state == ESP_OTA_IMG_PENDING_VERIFY) {
            ESP_LOGI(LOG_SOURCE, "Validando nuevo firmware tras el reinicio. Cancelando vuelta atras...");
            esp_ota_mark_app_valid_cancel_rollback();
        }
    }
}

static void firmware_download_task(void *parameter) {
    bluetooth_server_pause();
    ESP_LOGI(LOG_SOURCE, "Iniciando descarga segura HTTPS OTA desde: %s", pending_download_address);

    esp_http_client_config_t http_client_configuration = {.url = pending_download_address,
                                                          .timeout_ms = 15000,
                                                          .cert_pem = (const char *)server_certificate_start};

    esp_https_ota_config_t firmware_update_configuration = {.http_config = &http_client_configuration,
                                                            .bulk_flash_erase = true};

    esp_err_t update_result = esp_https_ota(&firmware_update_configuration);

    if (update_result == ESP_OK) {
        ESP_LOGI(LOG_SOURCE, "Actualizacion remota completada con exito. Reiniciando nodo...");
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_restart();
    } else {
        ESP_LOGE(LOG_SOURCE, "Fallo en la actualizacion remota (0x%02X). Reanudando BLE...", update_result);
        firmware_update_in_progress = false;
        bluetooth_server_resume();
    }

    vTaskDelete(NULL);
}

void firmware_update_trigger_asynchronous(const char *download_address) {
    if (firmware_update_in_progress || download_address == NULL) {
        return;
    }

    while (*download_address == ' ') {
        download_address++;
    }

    if (strncmp(download_address, "http://", 7) != 0 && strncmp(download_address, "https://", 8) != 0) {
        ESP_LOGW(LOG_SOURCE, "URL OTA no valida o vacia ('%s'); omitiendo actualizacion", download_address);
        return;
    }

    firmware_update_in_progress = true;
    strncpy(pending_download_address, download_address, sizeof(pending_download_address) - 1);
    pending_download_address[sizeof(pending_download_address) - 1] = '\0';

    xTaskCreate(firmware_download_task, "firmware_download_task", 8192, NULL, 5, NULL);
}

void firmware_update_process_shared_attributes(const char *json_payload) {
    cJSON *json_root = cJSON_Parse(json_payload);
    if (json_root == NULL) {
        return;
    }

    cJSON *shared_attributes = cJSON_GetObjectItem(json_root, "shared");
    if (!shared_attributes) {
        shared_attributes = json_root;
    }

    cJSON *target_version_item = cJSON_GetObjectItem(shared_attributes, "targetFwVer");
    cJSON *target_address_item = cJSON_GetObjectItem(shared_attributes, "targetFwUrl");

    if (target_version_item && target_address_item && cJSON_IsString(target_version_item) &&
        cJSON_IsString(target_address_item)) {
        const char *firmware_address = target_address_item->valuestring;
        while (*firmware_address == ' ') {
            firmware_address++;
        }

        if (strcmp(FIRMWARE_VERSION, target_version_item->valuestring) != 0) {
            if (strncmp(firmware_address, "http://", 7) == 0 ||
                strncmp(firmware_address, "https://", 8) == 0) {
                ESP_LOGI(LOG_SOURCE, "Nueva version disponible (%s -> %s)", FIRMWARE_VERSION,
                         target_version_item->valuestring);
                firmware_update_trigger_asynchronous(firmware_address);
            } else {
                ESP_LOGW(LOG_SOURCE, "Version objetivo '%s' detectada sin URL valida; OTA ignorada",
                         target_version_item->valuestring);
            }
        }
    }

    cJSON_Delete(json_root);
}
