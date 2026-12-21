#include <stdbool.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "configuration.h"
#include "hygrometer.h"

#define HYGROMETER_CONFIGURATION_REGISTER 0x02
#define HYGROMETER_FOURTEEN_BIT_CONFIGURATION_SEQUENCE 0x1000

static const char *LOG_SOURCE = "HIGROMETRO";
static bool hygrometer_configured = false;

esp_err_t hygrometer_initialize(void) {
    if (i2c_bus_mutex == NULL || xSemaphoreTake(i2c_bus_mutex, pdMS_TO_TICKS(500)) != pdTRUE) {
        ESP_LOGW(LOG_SOURCE, "Timeout esperando mutex I2C al inicializar HDC1080");
        return ESP_ERR_TIMEOUT;
    }

    i2c_cmd_handle_t bus_command = i2c_cmd_link_create();
    i2c_master_start(bus_command);
    i2c_master_write_byte(bus_command, (HYGROMETER_I2C_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(bus_command, HYGROMETER_CONFIGURATION_REGISTER, true);
    i2c_master_write_byte(bus_command, (uint8_t)(HYGROMETER_FOURTEEN_BIT_CONFIGURATION_SEQUENCE >> 8), true);
    i2c_master_write_byte(bus_command, (uint8_t)(HYGROMETER_FOURTEEN_BIT_CONFIGURATION_SEQUENCE & 0xFF),
                          true);
    i2c_master_stop(bus_command);

    esp_err_t transfer_result = i2c_master_cmd_begin(I2C_MASTER_PORT, bus_command, pdMS_TO_TICKS(200));
    i2c_cmd_link_delete(bus_command);
    xSemaphoreGive(i2c_bus_mutex);

    if (transfer_result != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "Fallo configurando Pmod HYGRO en 0x%02X (err: 0x%02X)", HYGROMETER_I2C_ADDRESS,
                 transfer_result);
        hygrometer_configured = false;
        return transfer_result;
    }

    vTaskDelay(pdMS_TO_TICKS(20));
    hygrometer_configured = true;
    ESP_LOGI(LOG_SOURCE, "Sensor Pmod HYGRO (HDC1080) configurado en modo T+H 14 bits");
    return ESP_OK;
}

esp_err_t hygrometer_read_data(float *temperature_celsius, float *humidity_percentage) {
    if (temperature_celsius == NULL || humidity_percentage == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!hygrometer_configured) {
        if (hygrometer_initialize() != ESP_OK) {
            return ESP_FAIL;
        }
    }

    if (i2c_bus_mutex == NULL || xSemaphoreTake(i2c_bus_mutex, pdMS_TO_TICKS(500)) != pdTRUE) {
        ESP_LOGW(LOG_SOURCE, "Tiempo de espera agotado esperando el mutex del bus I2C");
        return ESP_ERR_TIMEOUT;
    }

    i2c_cmd_handle_t command_handle = i2c_cmd_link_create();
    i2c_master_start(command_handle);
    i2c_master_write_byte(command_handle, (HYGROMETER_I2C_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(command_handle, HYGROMETER_TEMPERATURE_REGISTER, true);
    i2c_master_stop(command_handle);

    esp_err_t operation_result = i2c_master_cmd_begin(I2C_MASTER_PORT, command_handle, pdMS_TO_TICKS(200));
    i2c_cmd_link_delete(command_handle);

    if (operation_result != ESP_OK) {
        xSemaphoreGive(i2c_bus_mutex);
        hygrometer_configured = false;
        ESP_LOGE(LOG_SOURCE, "Error al iniciar la medicion en el sensor HDC1080 (0x%02X)", operation_result);
        return operation_result;
    }

    vTaskDelay(pdMS_TO_TICKS(25));

    uint8_t raw_data[4] = {0};
    command_handle = i2c_cmd_link_create();
    i2c_master_start(command_handle);
    i2c_master_write_byte(command_handle, (HYGROMETER_I2C_ADDRESS << 1) | I2C_MASTER_READ, true);
    i2c_master_read(command_handle, raw_data, 3, I2C_MASTER_ACK);
    i2c_master_read_byte(command_handle, &raw_data[3], I2C_MASTER_NACK);
    i2c_master_stop(command_handle);

    operation_result = i2c_master_cmd_begin(I2C_MASTER_PORT, command_handle, pdMS_TO_TICKS(200));
    i2c_cmd_link_delete(command_handle);

    xSemaphoreGive(i2c_bus_mutex);

    if (operation_result != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "Error al leer los 4 bytes del sensor HDC1080 (0x%02X)", operation_result);
        return operation_result;
    }

    uint16_t raw_temperature = ((uint16_t)raw_data[0] << 8) | raw_data[1];
    uint16_t raw_humidity = ((uint16_t)raw_data[2] << 8) | raw_data[3];

    if (raw_temperature == 0xFFFF || raw_humidity == 0xFFFF) {
        ESP_LOGW(LOG_SOURCE, "Lectura invalida (0xFFFF) en HDC1080");
        return ESP_ERR_INVALID_RESPONSE;
    }

    float calculated_temperature = (((float)raw_temperature / 65536.0f) * 165.0f) - 40.0f;
    float calculated_humidity = ((float)raw_humidity / 65536.0f) * 100.0f;

    if (calculated_humidity < 0.0f)
        calculated_humidity = 0.0f;
    if (calculated_humidity > 100.0f)
        calculated_humidity = 100.0f;

    *temperature_celsius = roundf(calculated_temperature * 10.0f) / 10.0f;
    *humidity_percentage = roundf(calculated_humidity * 10.0f) / 10.0f;

    ESP_LOGI(LOG_SOURCE, "Temperatura: %.1f C | Humedad: %.1f %%", *temperature_celsius,
             *humidity_percentage);
    return ESP_OK;
}
