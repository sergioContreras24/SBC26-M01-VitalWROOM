#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "ota.h"

#include "oled.h"
#include "pill_dispenser.h"
#include "text.h"

#define VALIDATION_DELAY_US (20 * 1000 * 1000)
#define DOWNLOAD_TIMEOUT_MS 15000
#define HTTP_RECEIVE_BUFFER_SIZE 4096
#define HTTP_SEND_BUFFER_SIZE 1024
#define OTA_TASK_STACK_SIZE 8192
#define OTA_TASK_PRIORITY 5
#define DOWNLOAD_ATTEMPTS 2
#define REBOOT_DELAY_MS 1500
#define ERROR_MESSAGE_TIME_MS 3000

static const char *TAG = "OTA";

extern const uint8_t server_certificate_pem_start[] asm("_binary_ca_cert_pem_start");

static volatile bool update_in_progress = false;
static char download_url[OTA_MAXIMUM_URL_LENGTH];
static esp_timer_handle_t validation_timer = NULL;

static void validation_timer_callback(void *argument)
{
    ESP_LOGI(TAG, "Firmware nuevo funcionando correctamente, se confirma");
    esp_ota_mark_app_valid_cancel_rollback();
}

void ota_initialize(void)
{
    const esp_partition_t *running_partition = esp_ota_get_running_partition();
    esp_ota_img_states_t image_state;

    if (esp_ota_get_state_partition(running_partition, &image_state) != ESP_OK || image_state != ESP_OTA_IMG_PENDING_VERIFY) {
        return;
    }

    ESP_LOGW(TAG, "Firmware nuevo pendiente de confirmar, se validara en 20 s");

    esp_timer_create_args_t timer_arguments = {
        .callback = validation_timer_callback,
        .name = "ota_validation",
    };

    if (esp_timer_create(&timer_arguments, &validation_timer) == ESP_OK) {
        esp_timer_start_once(validation_timer, VALIDATION_DELAY_US);
    }
}

void ota_log_firmware_version(void)
{
    ESP_LOGI(TAG, "===== Firmware version %s =====", FIRMWARE_VERSION);
}

bool ota_is_in_progress(void)
{
    return update_in_progress;
}

static esp_err_t download_and_install(void)
{
    esp_err_t result = ESP_FAIL;

    for (int attempt = 0; attempt < DOWNLOAD_ATTEMPTS; attempt++) {
        esp_http_client_config_t http_configuration = {
            .url = download_url,
            .timeout_ms = DOWNLOAD_TIMEOUT_MS,
            .keep_alive_enable = true,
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

static void ota_task(void *argument)
{
    ESP_LOGI(TAG, "Iniciando descarga desde %s", download_url);

    oled_show_message("ACTUALIZANDO", "Descargando", "firmware...", "No apague");

    esp_err_t result = download_and_install();

    if (result == ESP_OK) {
        ESP_LOGI(TAG, "OTA completada, reiniciando...");
        oled_show_message("ACTUALIZADO", "Reiniciando...", NULL, NULL);
        vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
        esp_restart();
    }

    ESP_LOGE(TAG, "Error en la OTA (%s), se mantiene el firmware actual", esp_err_to_name(result));
    oled_show_message("ERROR OTA", "Se mantiene la", "version actual", NULL);
    vTaskDelay(pdMS_TO_TICKS(ERROR_MESSAGE_TIME_MS));

    update_in_progress = false;
    vTaskDelete(NULL);
}

void ota_start_update(const char *url)
{
    if (url == NULL || strlen(url) >= OTA_MAXIMUM_URL_LENGTH) {
        ESP_LOGE(TAG, "URL de firmware no valida");

        return;
    }

    if (update_in_progress) {
        return;
    }

    if (!pill_dispenser_is_idle()) {
        ESP_LOGW(TAG, "Hay una toma pendiente, la OTA se aplaza");

        return;
    }

    text_copy(download_url, sizeof(download_url), url);
    update_in_progress = true;

    if (xTaskCreate(ota_task, "ota", OTA_TASK_STACK_SIZE, NULL, OTA_TASK_PRIORITY, NULL) != pdPASS) {
        update_in_progress = false;
        ESP_LOGE(TAG, "No se ha podido crear la tarea de OTA");
    }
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

    cJSON *target_version = cJSON_GetObjectItem(attributes, "targetFwVer");
    cJSON *target_url = cJSON_GetObjectItem(attributes, "targetFwUrl");

    if (cJSON_IsString(target_version) && cJSON_IsString(target_url)) {
        if (strlen(target_url->valuestring) > 0 && strcmp(FIRMWARE_VERSION, target_version->valuestring) != 0) {
            ESP_LOGI(TAG, "Nueva version detectada (actual: %s, objetivo: %s)", FIRMWARE_VERSION, target_version->valuestring);
            ota_start_update(target_url->valuestring);
        } else {
            ESP_LOGI(TAG, "Version actualizada (%s), no hace falta OTA", FIRMWARE_VERSION);
        }
    }

    cJSON_Delete(root);
}
