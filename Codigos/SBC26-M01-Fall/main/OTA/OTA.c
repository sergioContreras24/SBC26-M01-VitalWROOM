#include "OTA.h"
#include "fall_detector.h"
#include "cJSON.h"
#include "power_management.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define VALIDATION_DELAY_MICROSECONDS (20ULL * 1000 * 1000)
#define MAXIMUM_FIRMWARE_ADDRESS_LENGTH 384

static const char *LOG_SOURCE = "OTA";
static atomic_bool in_progress;
static atomic_bool pending_validation;
static char firmware_download_address[MAXIMUM_FIRMWARE_ADDRESS_LENGTH];
static char requested_version[sizeof(((esp_app_desc_t *)0)->version)];

const char *installed_firmware_version(void) {
    return esp_app_get_description()->version;
}

void apply_firmware_version_features(void) {
    ESP_LOGI(LOG_SOURCE, "===== Firmware version %s =====", installed_firmware_version());
}

static void validate_boot(void *callback_argument) {
    if (fall_sensor_is_operational()) {
        const esp_err_t validation = esp_ota_mark_app_valid_cancel_rollback();
        if (validation == ESP_OK) {
            atomic_store(&pending_validation, false);
            ESP_LOGI(LOG_SOURCE, "Firmware confirmado: MPU6050 operativo");
            return;
        }
        ESP_LOGE(LOG_SOURCE, "Confirmacion de OTA: %s", esp_err_to_name(validation));
    } else {
        ESP_LOGE(LOG_SOURCE, "Firmware pendiente sin muestras validas del MPU6050");
    }
    const esp_err_t error_result = esp_ota_mark_app_invalid_rollback_and_reboot();
    ESP_LOGE(LOG_SOURCE, "No se pudo revertir la OTA: %s", esp_err_to_name(error_result));
}

void configure_ota(void) {
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK ||
        state != ESP_OTA_IMG_PENDING_VERIFY)
        return;

    atomic_store(&pending_validation, true);
    const esp_timer_create_args_t config = {.callback = validate_boot, .name = "validacion_ota"};
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&config, &timer));
    ESP_ERROR_CHECK(esp_timer_start_once(timer, VALIDATION_DELAY_MICROSECONDS));
}

static esp_err_t verify_transport(esp_http_client_event_t *reported_event) {
    if (reported_event->event_id == HTTP_EVENT_ON_CONNECTED &&
        esp_http_client_get_transport_type(reported_event->client) != HTTP_TRANSPORT_OVER_SSL) {
        bool *is_secure_web_address = reported_event->user_data;
        *is_secure_web_address = false;
    }
    return ESP_OK;
}

static esp_err_t download_firmware(void) {
    bool is_secure_web_address = true;
    const esp_http_client_config_t http = {
        .url = firmware_download_address,
        .timeout_ms = 15000,
        .keep_alive_enable = true,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .event_handler = verify_transport,
        .user_data = &is_secure_web_address,

        .buffer_size = 4096,
        .buffer_size_tx = 1024,
    };
    const esp_https_ota_config_t firmware_update_options = {.http_config = &http};
    esp_https_ota_handle_t ota;
    esp_err_t error_result = esp_https_ota_begin(&firmware_update_options, &ota);
    if (error_result != ESP_OK)
        return error_result;

    esp_app_desc_t new_value;
    error_result =
        is_secure_web_address ? esp_https_ota_get_img_desc(ota, &new_value) : ESP_ERR_INVALID_STATE;
    if (error_result == ESP_OK &&
        (strncmp(new_value.project_name, esp_app_get_description()->project_name,
                 sizeof(new_value.project_name)) ||
         strncmp(new_value.version, requested_version, sizeof(new_value.version)))) {
        ESP_LOGE(LOG_SOURCE, "La imagen no coincide con el proyecto y la version solicitados");
        error_result = ESP_ERR_INVALID_VERSION;
    }
    if (error_result == ESP_OK) {
        do {
            error_result = esp_https_ota_perform(ota);
        } while (error_result == ESP_ERR_HTTPS_OTA_IN_PROGRESS);
    }
    if (error_result == ESP_OK && is_secure_web_address && esp_https_ota_is_complete_data_received(ota)) {
        return esp_https_ota_finish(ota);
    }
    esp_https_ota_abort(ota);
    return error_result == ESP_OK ? ESP_ERR_INVALID_SIZE : error_result;
}

static void firmware_installation_task(void *callback_argument) {
    ESP_LOGI(LOG_SOURCE, "Descargando firmware %s", requested_version);
    prevent_sleep(true);
    const esp_err_t operation_outcome = download_firmware();
    prevent_sleep(false);
    if (operation_outcome == ESP_OK) {
        ESP_LOGI(LOG_SOURCE, "OTA preparada. El detector coordinara el reinicio");
        restart_after_firmware_update();
    } else {
        ESP_LOGE(LOG_SOURCE, "Error descargando la OTA: %s", esp_err_to_name(operation_outcome));
        atomic_store(&in_progress, false);
    }
    vTaskDelete(NULL);
}

static void request_firmware_installation(const char *version, const char *firmware_address) {
    if (strncmp(firmware_address, "https://", 8) != 0 ||
        strlen(firmware_address) >= sizeof(firmware_download_address) || !version[0] ||
        strlen(version) >= sizeof(requested_version)) {
        ESP_LOGW(LOG_SOURCE, "URL HTTPS o version OTA no valida");
        return;
    }
    if (atomic_load(&pending_validation) || atomic_exchange(&in_progress, true))
        return;

    snprintf(firmware_download_address, sizeof(firmware_download_address), "%s", firmware_address);
    snprintf(requested_version, sizeof(requested_version), "%s", version);
    if (xTaskCreate(firmware_installation_task, "OTA", 8192, NULL, 4, NULL) != pdPASS) {
        atomic_store(&in_progress, false);
        ESP_LOGE(LOG_SOURCE, "No se pudo crear la tarea OTA");
    }
}

bool process_firmware_shared_attributes(const char *json_data) {
    cJSON *json_document = cJSON_Parse(json_data);
    const cJSON *attributes = cJSON_GetObjectItemCaseSensitive(json_document, "shared");
    if (!attributes)
        attributes = json_document;

    const cJSON *version = cJSON_GetObjectItemCaseSensitive(attributes, "targetFwVer");
    const cJSON *firmware_address = cJSON_GetObjectItemCaseSensitive(attributes, "targetFwUrl");
    const bool has_target_version = cJSON_IsString(version);
    const bool has_download_address = cJSON_IsString(firmware_address);
    if (has_target_version && has_download_address &&
        strcmp(installed_firmware_version(), version->valuestring)) {
        request_firmware_installation(version->valuestring, firmware_address->valuestring);
    }
    cJSON_Delete(json_document);
    return has_target_version != has_download_address;
}
