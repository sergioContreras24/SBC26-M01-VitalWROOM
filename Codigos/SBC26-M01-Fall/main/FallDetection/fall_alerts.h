#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "fall_detection.h"
#include "esp_err.h"

typedef struct {
    uint32_t id;
    fall_result_t operation_outcome;
} fall_alert_t;

esp_err_t initialize_alert_queue(void);
esp_err_t record_fall_alert(const fall_result_t *operation_outcome);
bool peek_first_alert(fall_alert_t *pending_alert);
esp_err_t acknowledge_alert(uint32_t id);
