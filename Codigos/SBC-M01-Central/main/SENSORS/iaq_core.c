#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "configuration.h"
#include "iaq_core.h"

static const char *LOG_SOURCE = "CALIDAD_AIRE";

static float scale_to_percentage(float value, float lower_limit, float upper_limit) {
    if (value <= lower_limit) {
        return 0.0f;
    }
    if (value >= upper_limit) {
        return 100.0f;
    }
    float battery_charge_percentage = ((value - lower_limit) / (upper_limit - lower_limit)) * 100.0f;
    return roundf(battery_charge_percentage * 10.0f) / 10.0f;
}

float carbon_dioxide_reading_to_percentage(uint16_t carbon_dioxide_reading_parts_per_million) {
    return scale_to_percentage((float)carbon_dioxide_reading_parts_per_million,
                               AIR_QUALITY_MINIMUM_CARBON_DIOXIDE_PARTS_PER_MILLION,
                               AIR_QUALITY_MAXIMUM_CARBON_DIOXIDE_PARTS_PER_MILLION);
}

float organic_compound_reading_to_percentage(uint16_t volatile_organic_compound_reading_parts_per_billion) {
    return scale_to_percentage((float)volatile_organic_compound_reading_parts_per_billion,
                               AIR_QUALITY_MINIMUM_ORGANIC_COMPOUNDS_PARTS_PER_BILLION,
                               AIR_QUALITY_MAXIMUM_ORGANIC_COMPOUNDS_PARTS_PER_BILLION);
}

esp_err_t air_quality_read_data(air_quality_data_t *data) {
    if (data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (i2c_bus_mutex == NULL || xSemaphoreTake(i2c_bus_mutex, pdMS_TO_TICKS(500)) != pdTRUE) {
        ESP_LOGW(LOG_SOURCE, "Tiempo de espera agotado esperando el mutex I2C");
        return ESP_ERR_TIMEOUT;
    }

    uint8_t raw_buffer[9] = {0};
    i2c_cmd_handle_t bus_command = i2c_cmd_link_create();
    i2c_master_start(bus_command);
    i2c_master_write_byte(bus_command, (AIR_QUALITY_I2C_ADDRESS << 1) | I2C_MASTER_READ, true);
    i2c_master_read(bus_command, raw_buffer, 8, I2C_MASTER_ACK);
    i2c_master_read_byte(bus_command, &raw_buffer[8], I2C_MASTER_NACK);
    i2c_master_stop(bus_command);

    esp_err_t transfer_result = i2c_master_cmd_begin(I2C_MASTER_PORT, bus_command, pdMS_TO_TICKS(200));
    i2c_cmd_link_delete(bus_command);
    xSemaphoreGive(i2c_bus_mutex);

    if (transfer_result != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "Error leyendo sensor iAQ-Core (0x%02X)", transfer_result);
        return transfer_result;
    }

    uint16_t carbon_dioxide_reading_parts_per_million = ((uint16_t)raw_buffer[0] << 8) | raw_buffer[1];
    uint8_t status = raw_buffer[2];
    uint16_t volatile_organic_compound_reading_parts_per_billion =
        ((uint16_t)raw_buffer[7] << 8) | raw_buffer[8];

    data->carbon_dioxide_parts_per_million = carbon_dioxide_reading_parts_per_million;
    data->carbon_dioxide_percentage =
        carbon_dioxide_reading_to_percentage(carbon_dioxide_reading_parts_per_million);
    data->volatile_organic_compounds_parts_per_billion = volatile_organic_compound_reading_parts_per_billion;
    data->volatile_organic_compounds_percentage =
        organic_compound_reading_to_percentage(volatile_organic_compound_reading_parts_per_billion);
    data->sensor_status = status;

    if (status == AIR_QUALITY_STATUS_WARMING_UP) {
        ESP_LOGI(LOG_SOURCE, "Sensor iAQ-Core calentando...");
    } else if (status == AIR_QUALITY_STATUS_OK) {
        ESP_LOGI(LOG_SOURCE, "CO2: %.1f%% | TVOC: %.1f%% (Estado: Correcto)", data->carbon_dioxide_percentage,
                 data->volatile_organic_compounds_percentage);
    } else {
        ESP_LOGW(LOG_SOURCE, "CO2: %.1f%% | TVOC: %.1f%% (Estado: 0x%02X)", data->carbon_dioxide_percentage,
                 data->volatile_organic_compounds_percentage, status);
    }

    return ESP_OK;
}
