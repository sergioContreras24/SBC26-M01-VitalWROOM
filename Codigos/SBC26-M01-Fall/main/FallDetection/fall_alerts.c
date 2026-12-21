#include "fall_alerts.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include <string.h>

#define MAXIMUM_ALERTS 16
#define ALERT_QUEUE_STORAGE_KEY "cola_v1"

typedef struct {
    uint32_t next_identifier;
    uint32_t quantity;
    fall_alert_t alert_queue[MAXIMUM_ALERTS];
} fall_alert_queue_t;

static fall_alert_queue_t queue_handle;
static SemaphoreHandle_t mutex;
static nvs_handle_t alert_storage_handle;

static esp_err_t save_entry(const fall_alert_queue_t *new_value) {
    esp_err_t error_result =
        nvs_set_blob(alert_storage_handle, ALERT_QUEUE_STORAGE_KEY, new_value, sizeof(*new_value));
    if (error_result == ESP_OK)
        error_result = nvs_commit(alert_storage_handle);
    if (error_result == ESP_OK)
        queue_handle = *new_value;
    return error_result;
}

esp_err_t initialize_alert_queue(void) {
    esp_err_t error_result = nvs_open("caidas", NVS_READWRITE, &alert_storage_handle);
    if (error_result != ESP_OK)
        return error_result;

    size_t length = sizeof(queue_handle);
    error_result = nvs_get_blob(alert_storage_handle, ALERT_QUEUE_STORAGE_KEY, &queue_handle, &length);
    if (error_result == ESP_ERR_NVS_NOT_FOUND) {
        queue_handle = (fall_alert_queue_t){.next_identifier = esp_random() | 1U};
        error_result = ESP_OK;
    }
    if (error_result == ESP_OK && (length != sizeof(queue_handle) || !queue_handle.next_identifier ||
                                   queue_handle.quantity > MAXIMUM_ALERTS)) {
        error_result = ESP_ERR_INVALID_SIZE;
    }
    if (error_result != ESP_OK) {
        nvs_close(alert_storage_handle);
        return error_result;
    }
    mutex = xSemaphoreCreateMutex();
    if (!mutex) {
        nvs_close(alert_storage_handle);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t record_fall_alert(const fall_result_t *operation_outcome) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    esp_err_t error_result = ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    if (queue_handle.quantity < MAXIMUM_ALERTS) {
        fall_alert_queue_t new_value = queue_handle;
        new_value.alert_queue[new_value.quantity++] = (fall_alert_t){
            .id = new_value.next_identifier,
            .operation_outcome = *operation_outcome,
        };
        if (++new_value.next_identifier == 0)
            new_value.next_identifier = 1;
        error_result = save_entry(&new_value);
    }
    xSemaphoreGive(mutex);
    return error_result;
}

bool peek_first_alert(fall_alert_t *pending_alert) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    const bool has_pending_alert = queue_handle.quantity > 0;
    if (has_pending_alert)
        *pending_alert = queue_handle.alert_queue[0];
    xSemaphoreGive(mutex);
    return has_pending_alert;
}

esp_err_t acknowledge_alert(uint32_t id) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    esp_err_t error_result = ESP_ERR_INVALID_STATE;
    if (queue_handle.quantity && queue_handle.alert_queue[0].id == id) {
        fall_alert_queue_t new_value = queue_handle;
        --new_value.quantity;
        memmove(new_value.alert_queue, new_value.alert_queue + 1,
                new_value.quantity * sizeof(new_value.alert_queue[0]));
        new_value.alert_queue[new_value.quantity] = (fall_alert_t){0};
        error_result = save_entry(&new_value);
    }
    xSemaphoreGive(mutex);
    return error_result;
}
