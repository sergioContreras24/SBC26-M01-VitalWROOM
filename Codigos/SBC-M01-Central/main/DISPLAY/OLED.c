#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "ssd1306.h"
#include "configuration.h"
#include "OLED.h"

static const char *LOG_SOURCE = "PANTALLA_OLED";

static SSD1306_t display_device;
static bool display_initialized = false;
static bool display_turned_off = false;
static bool low_contrast_active = false;
static int64_t dark_start_time_milliseconds = 0;
static int64_t test_alert_end_time_milliseconds = 0;
static int64_t satellite_alert_end_time_milliseconds = 0;
static char satellite_alert_banner[20] = {0};
static char current_display_state[24] = "NORMAL";

static void render_padded_line(int page, const char *text, bool invert) {
    char line_buffer[17];
    snprintf(line_buffer, sizeof(line_buffer), "%-16.16s", text);
    ssd1306_display_text(&display_device, page, line_buffer, 16, invert);
}

static void render_temperature_humidity_line(int page, float temperature_celsius, float humidity_percentage,
                                             bool warning_temperature, bool warning_humidity) {
    if (temperature_celsius < -99.9f)
        temperature_celsius = -99.9f;
    if (temperature_celsius > 999.9f)
        temperature_celsius = 999.9f;
    if (humidity_percentage < 0.0f)
        humidity_percentage = 0.0f;
    if (humidity_percentage > 100.0f)
        humidity_percentage = 100.0f;

    char raw_temperature_reading[16];
    char raw_humidity_reading[16];
    char temperature_cell[9];
    char humidity_cell[9];
    char full_line[17];

    snprintf(raw_temperature_reading, sizeof(raw_temperature_reading), "T:%.1fC", temperature_celsius);
    snprintf(raw_humidity_reading, sizeof(raw_humidity_reading), "H:%.1f%%", humidity_percentage);

    snprintf(temperature_cell, sizeof(temperature_cell), "%-8.8s", raw_temperature_reading);
    snprintf(humidity_cell, sizeof(humidity_cell), "%-8.8s", raw_humidity_reading);
    snprintf(full_line, sizeof(full_line), "%.8s%.8s", temperature_cell, humidity_cell);

    if (warning_temperature && warning_humidity) {
        ssd1306_display_text(&display_device, page, full_line, 16, true);
    } else if (warning_temperature) {
        ssd1306_display_text(&display_device, page, full_line, 16, false);
        ssd1306_display_text(&display_device, page, temperature_cell, 8, true);
    } else if (warning_humidity) {
        ssd1306_display_text(&display_device, page, full_line, 16, true);
        ssd1306_display_text(&display_device, page, temperature_cell, 8, false);
    } else {
        ssd1306_display_text(&display_device, page, full_line, 16, false);
    }
}

void display_initialize(void) {
    if (i2c_bus_mutex == NULL || xSemaphoreTake(i2c_bus_mutex, pdMS_TO_TICKS(500)) != pdTRUE) {
        ESP_LOGE(LOG_SOURCE, "No se pudo tomar el mutex I2C para inicializar OLED");
        return;
    }

    i2c_device_add(&display_device, I2C_MASTER_PORT, -1, DISPLAY_I2C_ADDRESS);
    ssd1306_init(&display_device, DISPLAY_WIDTH, DISPLAY_HEIGHT);
    ssd1306_clear_screen(&display_device, false);
    ssd1306_contrast(&display_device, 0xFF);
    ssd1306_display_on(&display_device);

    render_padded_line(0, "VWRM CENTRAL", true);
    render_padded_line(3, "Iniciando...", false);

    xSemaphoreGive(i2c_bus_mutex);

    display_initialized = true;
    display_turned_off = false;
    ESP_LOGI(LOG_SOURCE, "Pantalla OLED inicializada correctamente (0x3C)");
}

void display_trigger_test_alert(uint32_t duration_milliseconds) {
    int64_t current_milliseconds = esp_timer_get_time() / 1000;
    test_alert_end_time_milliseconds = current_milliseconds + (int64_t)duration_milliseconds;
}

void display_trigger_satellite_alert(const char *node_id, const char *alert_text,
                                     uint32_t duration_milliseconds) {
    int64_t current_milliseconds = esp_timer_get_time() / 1000;
    satellite_alert_end_time_milliseconds = current_milliseconds + (int64_t)duration_milliseconds;

    if (alert_text != NULL && strlen(alert_text) > 0) {
        snprintf(satellite_alert_banner, sizeof(satellite_alert_banner), "!%.14s!", alert_text);
    } else if (node_id != NULL) {
        snprintf(satellite_alert_banner, sizeof(satellite_alert_banner), "!%.14s!", node_id);
    } else {
        strncpy(satellite_alert_banner, "!ALERTA SATELITE!", sizeof(satellite_alert_banner) - 1);
    }
    ESP_LOGW(LOG_SOURCE, "Alerta visual de nodo satelite en OLED: %s", satellite_alert_banner);
}

void display_silence_alarms(void) {
    test_alert_end_time_milliseconds = 0;
    satellite_alert_end_time_milliseconds = 0;
    satellite_alert_banner[0] = '\0';
    ESP_LOGI(LOG_SOURCE, "Avisos visuales en pantalla OLED silenciados");
}

const char *display_get_state_string(void) {
    return current_display_state;
}

bool display_is_night_sleep_active(void) {
    return display_turned_off;
}

void display_update(float temperature_celsius, float humidity_percentage, float carbon_dioxide_percentage,
                    float volatile_organic_compounds_percentage, uint8_t light_percentage,
                    power_source_t power_source, bool wifi_connected, bool access_point_active,
                    const environmental_thresholds_t *thresholds) {
    if (!display_initialized || thresholds == NULL) {
        return;
    }

    int64_t current_time_milliseconds = esp_timer_get_time() / 1000;
    bool test_alert_active = (current_time_milliseconds < test_alert_end_time_milliseconds);
    bool satellite_alert_active = (current_time_milliseconds < satellite_alert_end_time_milliseconds);

    bool temperature_above_critical_threshold =
        (temperature_celsius > thresholds->maximum_critical_temperature);
    bool temperature_below_critical_threshold =
        (temperature_celsius < thresholds->minimum_critical_temperature);
    bool critical_temperature =
        (temperature_above_critical_threshold || temperature_below_critical_threshold);

    bool humidity_above_critical_threshold = (humidity_percentage > thresholds->maximum_critical_humidity);
    bool humidity_below_critical_threshold = (humidity_percentage < thresholds->minimum_critical_humidity);
    bool critical_humidity = (humidity_above_critical_threshold || humidity_below_critical_threshold);

    bool critical_carbon_dioxide =
        (carbon_dioxide_percentage > thresholds->maximum_critical_carbon_dioxide_percentage);
    bool critical_organic_compounds =
        (volatile_organic_compounds_percentage > thresholds->maximum_critical_organic_compounds_percentage);

    int critical_count = (critical_temperature ? 1 : 0) + (critical_humidity ? 1 : 0) +
                         (critical_carbon_dioxide ? 1 : 0) + (critical_organic_compounds ? 1 : 0) +
                         (test_alert_active ? 1 : 0);

    bool temperature_above_warning_threshold =
        (!critical_temperature && temperature_celsius > thresholds->maximum_warning_temperature);
    bool temperature_below_warning_threshold =
        (!critical_temperature && temperature_celsius < thresholds->minimum_warning_temperature);
    bool warning_temperature = (temperature_above_warning_threshold || temperature_below_warning_threshold);

    bool humidity_above_warning_threshold =
        (!critical_humidity && humidity_percentage > thresholds->maximum_warning_humidity);
    bool humidity_below_warning_threshold =
        (!critical_humidity && humidity_percentage < thresholds->minimum_warning_humidity);
    bool warning_humidity = (humidity_above_warning_threshold || humidity_below_warning_threshold);

    bool warning_carbon_dioxide =
        (!critical_carbon_dioxide &&
         carbon_dioxide_percentage > thresholds->maximum_warning_carbon_dioxide_percentage);
    bool warning_organic_compounds =
        (!critical_organic_compounds &&
         volatile_organic_compounds_percentage > thresholds->maximum_warning_organic_compounds_percentage);

    int warning_count = (warning_temperature ? 1 : 0) + (warning_humidity ? 1 : 0) +
                        (warning_carbon_dioxide ? 1 : 0) + (warning_organic_compounds ? 1 : 0);

    bool any_alert_active = (satellite_alert_active || critical_count > 0 || warning_count > 0);

    if (light_percentage < DISPLAY_DARK_THRESHOLD_PERCENTAGE) {
        if (dark_start_time_milliseconds == 0) {
            dark_start_time_milliseconds = current_time_milliseconds;
        }
    } else {
        dark_start_time_milliseconds = 0;
    }

    int64_t elapsed_dark_milliseconds =
        (dark_start_time_milliseconds > 0) ? (current_time_milliseconds - dark_start_time_milliseconds) : 0;
    bool should_turn_off_display =
        (!any_alert_active && elapsed_dark_milliseconds >= DISPLAY_DARK_TIMEOUT_MILLISECONDS);
    bool should_dim_display =
        (!any_alert_active && (power_source == POWER_SOURCE_BATTERY_BACKUP ||
                               elapsed_dark_milliseconds >= DISPLAY_DARK_DIM_MILLISECONDS));

    if (i2c_bus_mutex == NULL || xSemaphoreTake(i2c_bus_mutex, pdMS_TO_TICKS(500)) != pdTRUE) {
        return;
    }

    if (should_turn_off_display) {
        if (!display_turned_off) {
            ssd1306_display_off(&display_device);
            display_turned_off = true;
            ESP_LOGI(LOG_SOURCE, "Luz <10%% durante 10 min sin avisos. OLED en REPOSO");
        }
        strncpy(current_display_state, "REPOSO", sizeof(current_display_state));
        xSemaphoreGive(i2c_bus_mutex);
        return;
    }

    if (display_turned_off) {
        ssd1306_display_on(&display_device);
        display_turned_off = false;
        ESP_LOGI(LOG_SOURCE, "OLED reactivada");
    }

    if (should_dim_display) {
        if (!low_contrast_active) {
            ssd1306_contrast(&display_device, 0x01);
            low_contrast_active = true;
        }
    } else if (low_contrast_active) {
        ssd1306_contrast(&display_device, 0xFF);
        low_contrast_active = false;
    }

    char line_text[32];

    if (satellite_alert_active || critical_count > 0) {
        strncpy(current_display_state, satellite_alert_active ? "ALERTA_NODO" : "CRITICO_AMBIENTAL",
                sizeof(current_display_state));

        if (satellite_alert_active) {
            render_padded_line(0, " ALERTA URGENTE ", true);
            render_padded_line(1, satellite_alert_banner, true);
        } else if (critical_count == 1) {
            render_padded_line(0, "  ! PELIGRO !   ", true);
            if (test_alert_active) {
                render_padded_line(1, " TEST DE ALARMA ", true);
            } else if (temperature_above_critical_threshold) {
                render_padded_line(1, " TEMP MUY ALTA  ", true);
            } else if (temperature_below_critical_threshold) {
                render_padded_line(1, " TEMP MUY BAJA  ", true);
            } else if (humidity_above_critical_threshold) {
                render_padded_line(1, "HUMEDAD MUY ALTA", true);
            } else if (humidity_below_critical_threshold) {
                render_padded_line(1, "HUMEDAD MUY BAJA", true);
            } else if (critical_carbon_dioxide) {
                render_padded_line(1, " CO2 PELIGROSO  ", true);
            } else {
                render_padded_line(1, "TVOC PELIGROSO  ", true);
            }
        } else {
            snprintf(line_text, sizeof(line_text), " ! %d PELIGROS ! ", critical_count);
            render_padded_line(0, line_text, true);
            render_padded_line(1, "REVISAR SALA YA!", true);
        }

        char critical_alert_lines[3][20];
        int position_index = 0;

        if (test_alert_active && position_index < 3) {
            snprintf(critical_alert_lines[position_index++], 20, "PRUEBA SISTEMA");
        }
        if (critical_temperature && position_index < 3) {
            snprintf(critical_alert_lines[position_index++], 20, "T:%.1fC (%s!)", temperature_celsius,
                     temperature_above_critical_threshold ? "ALTA" : "BAJA");
        }
        if (critical_humidity && position_index < 3) {
            snprintf(critical_alert_lines[position_index++], 20, "H:%.1f%% (%s!)", humidity_percentage,
                     humidity_above_critical_threshold ? "ALTA" : "BAJA");
        }
        if (critical_carbon_dioxide && position_index < 3) {
            snprintf(critical_alert_lines[position_index++], 20, "CO2:%.1f%% (>48%%)",
                     carbon_dioxide_percentage);
        }
        if (critical_organic_compounds && position_index < 3) {
            snprintf(critical_alert_lines[position_index++], 20, "TVOC:%.1f%%(>60%%)",
                     volatile_organic_compounds_percentage);
        }

        if (position_index == 0) {
            snprintf(critical_alert_lines[position_index++], 20, "T:%.1fC H:%.1f%%", temperature_celsius,
                     humidity_percentage);
            snprintf(critical_alert_lines[position_index++], 20, "CO2:%.1f%%", carbon_dioxide_percentage);
        } else if (position_index == 1) {
            snprintf(critical_alert_lines[position_index++], 20, "ACCION INMEDIATA");
        }

        for (int row = 0; row < 3; row++) {
            if (row < position_index) {
                render_padded_line(3 + row, critical_alert_lines[row], true);
            } else {
                render_padded_line(3 + row, "                ", false);
            }
        }

        if (warning_count > 0) {
            snprintf(line_text, sizeof(line_text), "+%d AVISO ACTIVO ", warning_count);
            render_padded_line(7, line_text, true);
        } else if (power_source == POWER_SOURCE_BATTERY_BACKUP) {
            render_padded_line(7, "MODO BATERIA ACT", true);
        } else {
            render_padded_line(7, "ATENCION REQUER.", true);
        }

        xSemaphoreGive(i2c_bus_mutex);
        return;
    }

    if (power_source == POWER_SOURCE_BATTERY_BACKUP) {
        render_padded_line(0, "  MODO BATERIA  ", true);
    } else {
        render_padded_line(0, "VWRM - HAB. 101", false);
    }

    if (warning_count > 0) {
        strncpy(current_display_state, "WARNING_AMBIENTAL", sizeof(current_display_state));
        if (warning_count == 1) {
            if (temperature_above_warning_threshold) {
                render_padded_line(1, "! AVISO T.ALTA !", true);
            } else if (temperature_below_warning_threshold) {
                render_padded_line(1, "! AVISO T.BAJA !", true);
            } else if (humidity_above_warning_threshold) {
                render_padded_line(1, "! HUMEDAD ALTA !", true);
            } else if (humidity_below_warning_threshold) {
                render_padded_line(1, "! HUMEDAD BAJA !", true);
            } else if (warning_carbon_dioxide) {
                render_padded_line(1, "! VENTILAR CO2 !", true);
            } else {
                render_padded_line(1, "! AIRE CARGADO !", true);
            }
        } else {
            snprintf(line_text, sizeof(line_text), "  ! %d AVISOS !  ", warning_count);
            render_padded_line(1, line_text, true);
        }
    } else {
        strncpy(current_display_state, should_dim_display ? "TENUE" : "NORMAL",
                sizeof(current_display_state));
        render_padded_line(1, "----------------", false);
    }

    render_temperature_humidity_line(3, temperature_celsius, humidity_percentage, warning_temperature,
                                     warning_humidity);

    snprintf(line_text, sizeof(line_text), "CO2: %.1f%%%s", carbon_dioxide_percentage,
             warning_carbon_dioxide ? " (!)" : "");
    render_padded_line(4, line_text, warning_carbon_dioxide);

    snprintf(line_text, sizeof(line_text), "TVOC:%.1f%%%s", volatile_organic_compounds_percentage,
             warning_organic_compounds ? " (!)" : "");
    render_padded_line(5, line_text, warning_organic_compounds);

    if (!wifi_connected && access_point_active) {
        render_padded_line(7, "SinWiFi AP:ACT", true);
    } else if (wifi_connected) {
        snprintf(line_text, sizeof(line_text), "WiFi:OK Luz:%u%%", light_percentage);
        render_padded_line(7, line_text, false);
    } else {
        snprintf(line_text, sizeof(line_text), "WiFi:-- Luz:%u%%", light_percentage);
        render_padded_line(7, line_text, false);
    }

    xSemaphoreGive(i2c_bus_mutex);
}
