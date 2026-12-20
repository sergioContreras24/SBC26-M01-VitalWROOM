#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "pill_dispenser.h"

#include "led.h"
#include "oled.h"
#include "ota.h"
#include "servo.h"
#include "storage.h"
#include "text.h"
#include "thingsboard.h"
#include "wifi.h"

#define CONFIRMATION_TIMEOUT_MS (CONFIG_CONFIRMATION_TIMEOUT_MIN * 60 * 1000)
#define REMINDER_INTERVAL_MS (CONFIG_REMINDER_INTERVAL_MIN * 60 * 1000)
#define ALARM_DELAY_MS (CONFIG_ALARM_DELAY_MIN * 60 * 1000)
#define TASK_PERIOD_MS 1000
#define MESSAGE_DISPLAY_TIME_MS 2000
#define MINIMUM_VALID_YEAR 2024
#define MINUTES_PER_DAY (24 * 60)
#define COMMAND_QUEUE_LENGTH 8
#define TASK_STACK_SIZE 4096
#define TASK_PRIORITY 5
#define DOSE_MESSAGE_SIZE 17
#define TIME_TEXT_SIZE 6
#define LIST_SEPARATORS ",; "

typedef struct {
    uint8_t hour;
    uint8_t minute;
    uint8_t doses;
} intake_t;

typedef enum {
    COMMAND_DISPENSE,
    COMMAND_CONFIRM,
    COMMAND_REFILL,
} command_type_t;

typedef struct {
    command_type_t type;
    uint8_t value;
} command_t;

typedef enum {
    STATE_IDLE,
    STATE_WAITING_FOR_CONFIRMATION,
    STATE_INTAKE_NOT_CONFIRMED,
} state_t;

static const char *TAG = "PASTILLERO";

static intake_t intakes[PILL_DISPENSER_MAXIMUM_INTAKES];
static uint8_t intake_count = 0;
static uint8_t remaining_doses = CONFIG_TRAY_SECTIONS;
static char schedule_text[SCHEDULE_TEXT_BUFFER_SIZE] = CONFIG_DEFAULT_SCHEDULE;
static char doses_text[DOSES_TEXT_BUFFER_SIZE] = CONFIG_DEFAULT_DOSES;

static volatile state_t state = STATE_IDLE;
static TickType_t waiting_started_at = 0;
static int last_checked_minute = -1;

static uint8_t pending_doses = 0;
static uint16_t reminders_sent = 0;
static bool alarm_sent = false;

static QueueHandle_t command_queue = NULL;
static SemaphoreHandle_t configuration_mutex = NULL;
static TaskHandle_t dispenser_task_handle = NULL;

static uint8_t parse_intakes(const char *schedule, const char *doses, intake_t *result)
{
    char buffer[SCHEDULE_TEXT_BUFFER_SIZE];
    uint8_t doses_list[PILL_DISPENSER_MAXIMUM_INTAKES];
    uint8_t doses_count = 0;
    uint8_t count = 0;
    char *context;
    char *item;

    text_copy(buffer, sizeof(buffer), doses);

    for (item = strtok_r(buffer, LIST_SEPARATORS, &context); item != NULL && doses_count < PILL_DISPENSER_MAXIMUM_INTAKES;
         item = strtok_r(NULL, LIST_SEPARATORS, &context)) {
        int value = atoi(item);

        if (value < 1 || value > PILL_DISPENSER_MAXIMUM_DOSES_PER_INTAKE) {
            return 0;
        }

        doses_list[doses_count++] = (uint8_t)value;
    }

    if (doses_count == 0) {
        return 0;
    }

    text_copy(buffer, sizeof(buffer), schedule);

    for (item = strtok_r(buffer, LIST_SEPARATORS, &context); item != NULL; item = strtok_r(NULL, LIST_SEPARATORS, &context)) {
        int hour;
        int minute;

        if (count >= PILL_DISPENSER_MAXIMUM_INTAKES || sscanf(item, "%d:%d", &hour, &minute) != 2 || hour < 0 || hour > 23 ||
            minute < 0 || minute > 59) {
            return 0;
        }

        result[count].hour = (uint8_t)hour;
        result[count].minute = (uint8_t)minute;
        result[count].doses = doses_list[(count < doses_count) ? count : doses_count - 1];
        count++;
    }

    return count;
}

static void save_configuration(void)
{
    if (!storage_write_dispenser_state(schedule_text, doses_text, remaining_doses)) {
        ESP_LOGE(TAG, "No se ha podido guardar la configuracion del pastillero");
    }
}

static bool apply_configuration(const char *schedule, const char *doses)
{
    intake_t new_intakes[PILL_DISPENSER_MAXIMUM_INTAKES];
    uint8_t count;

    if (schedule == NULL || doses == NULL || strlen(schedule) >= SCHEDULE_TEXT_BUFFER_SIZE ||
        strlen(doses) >= DOSES_TEXT_BUFFER_SIZE) {
        return false;
    }

    count = parse_intakes(schedule, doses, new_intakes);

    if (count == 0) {
        ESP_LOGE(TAG, "Configuracion no valida (horarios: %s, dosis: %s)", schedule, doses);

        return false;
    }

    xSemaphoreTake(configuration_mutex, portMAX_DELAY);

    memcpy(intakes, new_intakes, sizeof(intakes));
    intake_count = count;

    if (schedule != schedule_text) {
        text_copy(schedule_text, sizeof(schedule_text), schedule);
    }

    if (doses != doses_text) {
        text_copy(doses_text, sizeof(doses_text), doses);
    }

    save_configuration();

    xSemaphoreGive(configuration_mutex);

    ESP_LOGI(TAG, "Configuracion aplicada: %u tomas (horarios: %s, dosis: %s)", count, schedule, doses);

    return true;
}

bool pill_dispenser_set_schedule(const char *schedule)
{
    char doses[DOSES_TEXT_BUFFER_SIZE];

    xSemaphoreTake(configuration_mutex, portMAX_DELAY);
    text_copy(doses, sizeof(doses), doses_text);
    xSemaphoreGive(configuration_mutex);

    return apply_configuration(schedule, doses);
}

bool pill_dispenser_set_doses(const char *doses)
{
    char schedule[SCHEDULE_TEXT_BUFFER_SIZE];

    xSemaphoreTake(configuration_mutex, portMAX_DELAY);
    text_copy(schedule, sizeof(schedule), schedule_text);
    xSemaphoreGive(configuration_mutex);

    return apply_configuration(schedule, doses);
}

void pill_dispenser_get_configuration(char *schedule, size_t schedule_size, char *doses, size_t doses_size, uint8_t *remaining)
{
    xSemaphoreTake(configuration_mutex, portMAX_DELAY);

    text_copy(schedule, schedule_size, schedule_text);
    text_copy(doses, doses_size, doses_text);
    *remaining = remaining_doses;

    xSemaphoreGive(configuration_mutex);
}

static bool send_command(command_type_t type, uint8_t value)
{
    command_t command = {type, value};

    if (command_queue == NULL) {
        return false;
    }

    return xQueueSend(command_queue, &command, 0) == pdTRUE;
}

bool pill_dispenser_request_dispense(uint8_t doses)
{
    if (doses < 1 || doses > PILL_DISPENSER_MAXIMUM_DOSES_PER_INTAKE) {
        return false;
    }

    return send_command(COMMAND_DISPENSE, doses);
}

bool pill_dispenser_request_refill(uint8_t loaded_doses)
{
    if (loaded_doses < 1 || loaded_doses > CONFIG_TRAY_SECTIONS) {
        return false;
    }

    return send_command(COMMAND_REFILL, loaded_doses);
}

bool pill_dispenser_request_confirmation(void)
{
    return send_command(COMMAND_CONFIRM, 0);
}

void pill_dispenser_confirm_from_isr(void)
{
    command_t command = {COMMAND_CONFIRM, 0};
    BaseType_t higher_priority_task_woken = pdFALSE;

    if (command_queue == NULL) {
        return;
    }

    xQueueSendFromISR(command_queue, &command, &higher_priority_task_woken);
    portYIELD_FROM_ISR(higher_priority_task_woken);
}

bool pill_dispenser_is_idle(void)
{
    return state == STATE_IDLE;
}

static void set_remaining_doses(uint8_t doses)
{
    xSemaphoreTake(configuration_mutex, portMAX_DELAY);
    remaining_doses = doses;
    save_configuration();
    xSemaphoreGive(configuration_mutex);
}

static void show_take_medicine_message(uint8_t doses)
{
    char dose_line[DOSE_MESSAGE_SIZE];

    snprintf(dose_line, sizeof(dose_line), "Dosis: %u", doses);
    oled_show_message("TOME SU MEDICINA", dose_line, "Pulse el boton", "al recogerla");
}

static void start_waiting_for_confirmation(uint8_t doses)
{
    state = STATE_WAITING_FOR_CONFIRMATION;
    waiting_started_at = xTaskGetTickCount();
    pending_doses = doses;
    reminders_sent = 0;
    alarm_sent = false;
}

static void dispense(uint8_t doses, bool manual)
{
    uint8_t remaining = remaining_doses;

    if (remaining == 0) {
        ESP_LOGE(TAG, "Pastillero vacio, no se puede dispensar");
        oled_show_message("PASTILLERO VACIO", "Avise al", "personal para", "recargarlo");
        thingsboard_send_event("pastillero_vacio", 0, 0, true);
        vTaskDelay(pdMS_TO_TICKS(MESSAGE_DISPLAY_TIME_MS));

        return;
    }

    if (doses > remaining) {
        doses = remaining;
    }

    ESP_LOGI(TAG, "Dispensando %u dosis (%s)", doses, manual ? "manual" : "programada");
    oled_show_message("DISPENSANDO", "Espere...", NULL, NULL);

    for (uint8_t dose = 0; dose < doses; dose++) {
        servo_dispense_section();
        remaining--;
    }

    set_remaining_doses(remaining);
    thingsboard_send_event(manual ? "dispensado_manual" : "dispensado", doses, remaining, false);

    start_waiting_for_confirmation(doses);
    storage_write_pending_intake(doses);
    led_start_blinking();

    show_take_medicine_message(doses);
}

static void confirm_intake(void)
{
    if (state == STATE_IDLE) {
        return;
    }

    ESP_LOGI(TAG, "Toma confirmada");

    state = STATE_IDLE;
    pending_doses = 0;
    reminders_sent = 0;
    alarm_sent = false;
    storage_clear_pending_intake();
    led_stop_blinking();
    thingsboard_send_event("toma_confirmada", 0, remaining_doses, false);

    oled_show_message("TOMA CONFIRMADA", "Gracias", NULL, NULL);
    vTaskDelay(pdMS_TO_TICKS(MESSAGE_DISPLAY_TIME_MS));
}

static void refill(uint8_t loaded_doses)
{
    ESP_LOGI(TAG, "Bandeja recargada con %u dosis", loaded_doses);

    set_remaining_doses(loaded_doses);
    thingsboard_send_event("recargado", 0, loaded_doses, false);
}

static void show_pending_intake_message(void)
{
    oled_show_message("TOMA PENDIENTE", "Recoja su", "medicacion y", "pulse el boton");
}

static void check_pending_intake(void)
{
    if (state == STATE_IDLE) {
        return;
    }

    TickType_t elapsed = xTaskGetTickCount() - waiting_started_at;

    if (state == STATE_WAITING_FOR_CONFIRMATION && elapsed >= pdMS_TO_TICKS(CONFIRMATION_TIMEOUT_MS)) {
        ESP_LOGW(TAG, "Toma no confirmada en %d minutos", CONFIG_CONFIRMATION_TIMEOUT_MIN);

        state = STATE_INTAKE_NOT_CONFIRMED;
        thingsboard_send_event("toma_no_confirmada", pending_doses, remaining_doses, true);
        show_pending_intake_message();
    }

    if (!alarm_sent && elapsed >= pdMS_TO_TICKS(ALARM_DELAY_MS)) {
        ESP_LOGE(TAG, "Toma sin confirmar desde hace %d minutos: alarma", CONFIG_ALARM_DELAY_MIN);

        alarm_sent = true;
        thingsboard_send_event("alarma_toma", pending_doses, remaining_doses, true);
        oled_show_message("ALARMA", "Toma sin", "confirmar. Pulse", "el boton");

        return;
    }

    if (elapsed >= pdMS_TO_TICKS((uint32_t)(reminders_sent + 1) * REMINDER_INTERVAL_MS)) {
        reminders_sent++;
        ESP_LOGW(TAG, "Recordatorio %u de la toma pendiente", reminders_sent);

        thingsboard_send_event("recordatorio_toma", pending_doses, remaining_doses, false);
        show_pending_intake_message();
    }
}

static bool get_local_time(struct tm *local_time)
{
    time_t now;

    time(&now);
    localtime_r(&now, local_time);

    return local_time->tm_year + 1900 >= MINIMUM_VALID_YEAR;
}

static void check_schedule(const struct tm *local_time)
{
    int current_minute = local_time->tm_hour * 60 + local_time->tm_min;
    uint8_t doses = 0;

    if (current_minute == last_checked_minute) {
        return;
    }

    last_checked_minute = current_minute;

    xSemaphoreTake(configuration_mutex, portMAX_DELAY);
    for (uint8_t index = 0; index < intake_count; index++) {
        if (intakes[index].hour == local_time->tm_hour && intakes[index].minute == local_time->tm_min) {
            doses = intakes[index].doses;
            break;
        }
    }
    xSemaphoreGive(configuration_mutex);

    if (doses > 0) {
        dispense(doses, false);
    }
}

static void get_next_intake_text(const struct tm *local_time, bool time_is_valid, char *text, size_t text_size)
{
    int current_minute = local_time->tm_hour * 60 + local_time->tm_min;
    int shortest_wait = MINUTES_PER_DAY + 1;
    int next_index = -1;

    xSemaphoreTake(configuration_mutex, portMAX_DELAY);
    for (uint8_t index = 0; index < intake_count; index++) {
        int wait = (intakes[index].hour * 60 + intakes[index].minute) - current_minute;

        if (wait <= 0) {
            wait += MINUTES_PER_DAY;
        }

        if (wait < shortest_wait) {
            shortest_wait = wait;
            next_index = index;
        }
    }

    if (next_index < 0 || !time_is_valid) {
        snprintf(text, text_size, "--:--");
    } else {
        snprintf(text, text_size, "%02u:%02u", (unsigned)(intakes[next_index].hour % 100),
                 (unsigned)(intakes[next_index].minute % 100));
    }
    xSemaphoreGive(configuration_mutex);
}

static void update_display(const struct tm *local_time, bool time_is_valid)
{
    char current_time[TIME_TEXT_SIZE];
    char next_intake[TIME_TEXT_SIZE];

    if (state != STATE_IDLE || ota_is_in_progress()) {
        return;
    }

    if (time_is_valid) {
        snprintf(current_time, sizeof(current_time), "%02d:%02d", local_time->tm_hour, local_time->tm_min);
    } else {
        snprintf(current_time, sizeof(current_time), "--:--");
    }

    get_next_intake_text(local_time, time_is_valid, next_intake, sizeof(next_intake));
    oled_show_status(current_time, next_intake, remaining_doses, wifi_is_connected());
}

static void dispenser_task(void *argument)
{
    command_t command;
    struct tm local_time;
    bool time_is_valid;

    while (1) {
        if (xQueueReceive(command_queue, &command, pdMS_TO_TICKS(TASK_PERIOD_MS)) == pdTRUE) {
            switch (command.type) {
            case COMMAND_DISPENSE:
                dispense(command.value, true);
                break;
            case COMMAND_CONFIRM:
                confirm_intake();
                break;
            case COMMAND_REFILL:
                refill(command.value);
                break;
            }
        }

        time_is_valid = get_local_time(&local_time);

        if (time_is_valid && !ota_is_in_progress()) {
            check_schedule(&local_time);
        }

        check_pending_intake();
        update_display(&local_time, time_is_valid);
    }
}

static void restore_pending_intake(void)
{
    uint8_t doses;

    if (!storage_read_pending_intake(&doses)) {
        return;
    }

    ESP_LOGW(TAG, "Toma pendiente recuperada tras el reinicio (%u dosis)", doses);

    start_waiting_for_confirmation(doses);
    led_start_blinking();
    show_take_medicine_message(doses);
}

void pill_dispenser_initialize(void)
{
    char schedule[SCHEDULE_TEXT_BUFFER_SIZE];
    char doses[DOSES_TEXT_BUFFER_SIZE];
    uint8_t remaining;

    ESP_LOGI(TAG, "Configurando pastillero...");

    command_queue = xQueueCreate(COMMAND_QUEUE_LENGTH, sizeof(command_t));
    configuration_mutex = xSemaphoreCreateMutex();

    if (storage_read_dispenser_state(schedule, doses, &remaining)) {
        remaining_doses = (remaining > CONFIG_TRAY_SECTIONS) ? CONFIG_TRAY_SECTIONS : remaining;

        if (apply_configuration(schedule, doses)) {
            ESP_LOGI(TAG, "Pastillero configurado");
            restore_pending_intake();

            return;
        }
    }

    if (!apply_configuration(CONFIG_DEFAULT_SCHEDULE, CONFIG_DEFAULT_DOSES)) {
        ESP_LOGE(TAG, "Los horarios por defecto no son validos, revisa menuconfig");
    }

    restore_pending_intake();
}

void pill_dispenser_start(void)
{
    if (dispenser_task_handle != NULL) {
        return;
    }

    xTaskCreate(dispenser_task, "pill_dispenser", TASK_STACK_SIZE, NULL, TASK_PRIORITY, &dispenser_task_handle);
}
