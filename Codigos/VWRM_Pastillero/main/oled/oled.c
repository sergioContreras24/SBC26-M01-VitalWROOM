#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"
#include "ssd1306.h"

#include "oled.h"

#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 64
#define CHARACTERS_PER_LINE 16
#define FULL_CONTRAST 0xFF
#define NO_RESET_PIN (-1)

typedef enum {
    SCREEN_NONE,
    SCREEN_STATUS,
    SCREEN_MESSAGE,
} screen_t;

static const char *TAG = "OLED";

static SSD1306_t display;
static SemaphoreHandle_t display_mutex = NULL;
static screen_t current_screen = SCREEN_NONE;

static void write_line(int page, const char *text, bool inverted)
{
    char line[CHARACTERS_PER_LINE + 1];

    snprintf(line, sizeof(line), "%-*s", CHARACTERS_PER_LINE, (text != NULL) ? text : "");
    ssd1306_display_text(&display, page, line, CHARACTERS_PER_LINE, inverted);
}

void oled_initialize(void)
{
    ESP_LOGI(TAG, "Configurando pantalla OLED...");

    display_mutex = xSemaphoreCreateMutex();

    i2c_master_init(&display, CONFIG_OLED_SDA_GPIO, CONFIG_OLED_SCL_GPIO, NO_RESET_PIN);
    ssd1306_init(&display, DISPLAY_WIDTH, DISPLAY_HEIGHT);
    ssd1306_clear_screen(&display, false);
    ssd1306_contrast(&display, FULL_CONTRAST);

    oled_show_message("PASTILLERO", "VITAL-wROOM", NULL, "Iniciando...");

    ESP_LOGI(TAG, "Pantalla OLED configurada");
}

void oled_show_status(const char *current_time, const char *next_intake, uint8_t remaining_doses, bool connected)
{
    char line[32];

    xSemaphoreTake(display_mutex, portMAX_DELAY);

    if (current_screen != SCREEN_STATUS) {
        ssd1306_clear_screen(&display, false);
        current_screen = SCREEN_STATUS;
    }

    ssd1306_display_text_x3(&display, 0, current_time, strlen(current_time), false);

    snprintf(line, sizeof(line), "Proxima: %s", next_intake);
    write_line(4, line, false);

    snprintf(line, sizeof(line), "Quedan %u dosis", remaining_doses);
    write_line(5, line, false);

    write_line(7, connected ? "Red: conectado" : "Red: sin WiFi", false);

    xSemaphoreGive(display_mutex);
}

void oled_show_message(const char *line_1, const char *line_2, const char *line_3, const char *line_4)
{
    xSemaphoreTake(display_mutex, portMAX_DELAY);

    ssd1306_clear_screen(&display, false);
    current_screen = SCREEN_MESSAGE;

    write_line(0, line_1, true);
    write_line(2, line_2, false);
    write_line(4, line_3, false);
    write_line(6, line_4, false);

    xSemaphoreGive(display_mutex);
}
