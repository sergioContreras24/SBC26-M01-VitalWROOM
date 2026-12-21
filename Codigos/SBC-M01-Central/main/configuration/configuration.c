#include <stdbool.h>
#include <stdio.h>
#include "nvs_flash.h"
#include "esp_spiffs.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "spiffs.h"
#include "wifi.h"
#include "configuration.h"

static const char *LOG_SOURCE = "CONFIGURACION_CENTRAL";

SemaphoreHandle_t i2c_bus_mutex = NULL;
adc_oneshot_unit_handle_t shared_analog_converter_handle = NULL;

void configuration_non_volatile_storage(void) {
    esp_err_t initialization_result = nvs_flash_init();

    if (initialization_result == ESP_ERR_NVS_NO_FREE_PAGES ||
        initialization_result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        initialization_result = nvs_flash_init();
    }

    ESP_ERROR_CHECK(initialization_result);
}

void configuration_flash_file_system(void) {
    esp_vfs_spiffs_conf_t file_system_configuration = {
        .base_path = "/spiffs", .partition_label = NULL, .max_files = 6, .format_if_mount_failed = true};

    ESP_ERROR_CHECK(esp_vfs_spiffs_register(&file_system_configuration));
    create_configuration_file();
}

void configuration_network(void) {
    ESP_ERROR_CHECK(esp_netif_init());
}

void configuration_events(void) {
    ESP_ERROR_CHECK(esp_event_loop_create_default());
}

void configuration_network_interfaces(void) {
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
}

void configuration_i2c_bus(void) {
    if (i2c_bus_mutex == NULL) {
        i2c_bus_mutex = xSemaphoreCreateMutex();
    }

    i2c_config_t i2c_bus_configuration = {.mode = I2C_MODE_MASTER,
                                          .sda_io_num = I2C_MASTER_DATA_PIN,
                                          .scl_io_num = I2C_MASTER_CLOCK_PIN,
                                          .sda_pullup_en = GPIO_PULLUP_ENABLE,
                                          .scl_pullup_en = GPIO_PULLUP_ENABLE,
                                          .master.clk_speed = I2C_MASTER_FREQUENCY_HERTZ,
                                          .clk_flags = 0};

    ESP_ERROR_CHECK(i2c_param_config(I2C_MASTER_PORT, &i2c_bus_configuration));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_MASTER_PORT, I2C_MODE_MASTER, 0, 0, 0));
    i2c_set_timeout(I2C_MASTER_PORT, 0xFFFFF);

    ESP_LOGI(LOG_SOURCE, "Bus I2C inicializado en GPIO %d (SDA) y GPIO %d (SCL) a 100 kHz",
             I2C_MASTER_DATA_PIN, I2C_MASTER_CLOCK_PIN);
}

void configuration_analog_converter(void) {
    adc_oneshot_unit_init_cfg_t unit_configuration = {.unit_id = ADC_UNIT_1};

    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_configuration, &shared_analog_converter_handle));
    ESP_LOGI(LOG_SOURCE, "Unidad ADC1 inicializada");
}

void configuration_wireless_network(void) {
    wifi_initialize();
    wifi_register_event_handler();
}

void configuration_initialize(void) {
    configuration_non_volatile_storage();
    configuration_flash_file_system();

    configuration_network();
    configuration_events();
    configuration_network_interfaces();

    configuration_i2c_bus();
    configuration_analog_converter();
    configuration_wireless_network();
}
