#include "fall_detector.h"
#include "fall_alerts.h"
#include "fall_detection.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mpu6050.h"
#include "sdkconfig.h"
#include <stdatomic.h>

#define SAMPLE_QUEUE_POLL_MILLISECONDS 50
#define BACKUP_SAMPLE_QUEUE_POLL_MILLISECONDS 200
#define CAPTURE_AFTER_INTERRUPT_MILLISECONDS 250
#define SENSOR_RETRY_MILLISECONDS 1000
#define MAXIMUM_TIME_WITHOUT_SAMPLES_MILLISECONDS 250

static const char *LOG_SOURCE = "CAIDA";
static atomic_bool sensor_operational;
static atomic_bool firmware_update_restart;

bool fall_sensor_is_operational(void) {
    return atomic_load(&sensor_operational);
}

void restart_after_firmware_update(void) {
    atomic_store(&firmware_update_restart, true);
}

#ifdef CONFIG_CAIDA_MPU_INT_HABILITADA
static const gpio_num_t interrupt_pin = (gpio_num_t)CONFIG_CAIDA_MPU_INT_GPIO;

static void movement_interrupt_handler(void *callback_argument) {

    gpio_intr_disable(interrupt_pin);
    BaseType_t wakeup_timer = pdFALSE;
    vTaskNotifyGiveFromISR((TaskHandle_t)callback_argument, &wakeup_timer);
    if (wakeup_timer)
        portYIELD_FROM_ISR();
}
#endif

static bool prepare_interrupt_pin(void) {
#ifdef CONFIG_CAIDA_MPU_INT_HABILITADA
    if (interrupt_pin == CONFIG_CAIDA_MPU_SDA_GPIO || interrupt_pin == CONFIG_CAIDA_MPU_SCL_GPIO) {
        ESP_LOGW(LOG_SOURCE, "GPIO INT coincide con SDA o SCL. Se usara la revision periodica");
        return false;
    }

    const gpio_config_t input = {
        .pin_bit_mask = 1ULL << interrupt_pin,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t error_result = gpio_config(&input);
    if (error_result == ESP_OK) {
        error_result = gpio_install_isr_service(0);
        if (error_result == ESP_ERR_INVALID_STATE)
            error_result = ESP_OK;
    }
    if (error_result == ESP_OK)
        error_result = esp_sleep_enable_gpio_wakeup();
    if (error_result == ESP_OK)
        error_result =
            gpio_isr_handler_add(interrupt_pin, movement_interrupt_handler, xTaskGetCurrentTaskHandle());
    if (error_result == ESP_OK) {
        gpio_intr_disable(interrupt_pin);
        return true;
    }
    ESP_LOGW(LOG_SOURCE, "INT de movimiento no disponible: %s", esp_err_to_name(error_result));
#endif
    return false;
}

static bool wait_for_samples(uint32_t delay_milliseconds, bool use_movement_interrupt) {
    const TickType_t wait_time = pdMS_TO_TICKS(delay_milliseconds);
#ifdef CONFIG_CAIDA_MPU_INT_HABILITADA
    if (use_movement_interrupt && gpio_wakeup_enable(interrupt_pin, GPIO_INTR_HIGH_LEVEL) == ESP_OK) {
        gpio_intr_enable(interrupt_pin);
        const bool notification_sent = ulTaskNotifyTake(pdTRUE, wait_time) != 0;
        gpio_intr_disable(interrupt_pin);
        gpio_wakeup_disable(interrupt_pin);

        const bool simultaneous_capture = ulTaskNotifyTake(pdTRUE, 0) != 0;
        return notification_sent || simultaneous_capture;
    }
#endif
    vTaskDelay(wait_time);
    return false;
}

static esp_err_t initialize_sensor(i2c_master_bus_handle_t *bus) {
    if (!*bus) {
        const i2c_master_bus_config_t config = {
            .i2c_port = I2C_NUM_0,
            .sda_io_num = CONFIG_CAIDA_MPU_SDA_GPIO,
            .scl_io_num = CONFIG_CAIDA_MPU_SCL_GPIO,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = true,
        };
        esp_err_t error_result = i2c_new_master_bus(&config, bus);
        if (error_result != ESP_OK)
            return error_result;
    }
    return mpu6050_initialize(*bus);
}

static int64_t batch_time(fall_detector_t *detector, size_t quantity, int64_t capture_window) {
    const int64_t first_item = capture_window - (int64_t)(quantity - 1) * MPU6050_SAMPLE_PERIOD_MILLISECONDS;
    if (detector->last_sample_milliseconds < 0)
        return first_item;

    const int64_t expected_value = detector->last_sample_milliseconds + MPU6050_SAMPLE_PERIOD_MILLISECONDS;
    const int64_t difference = first_item - expected_value;
    if (difference < -MAXIMUM_FALL_SAMPLE_GAP_MILLISECONDS ||
        difference > MAXIMUM_FALL_SAMPLE_GAP_MILLISECONDS) {
        mark_fall_samples_missing(detector);
        return first_item;
    }
    return expected_value + (difference > 0) - (difference < 0);
}

static void process_sample_batch(fall_detector_t *detector, const mpu6050_reading_t *samples, size_t quantity,
                                 int64_t capture_window, fall_result_t *pending_item) {
    int64_t t = batch_time(detector, quantity, capture_window);
    for (size_t i = 0; i < quantity; ++i, t += MPU6050_SAMPLE_PERIOD_MILLISECONDS) {
        const fall_state_t earlier_value = detector->state;
        fall_result_t operation_outcome;
        if (process_fall_sample(detector, &samples[i], t, &operation_outcome)) {
            ESP_LOGW(LOG_SOURCE, "Posible caida: pico %.2f g, quietud %u ms",
                     (double)operation_outcome.peak_impact_in_gravity_units,
                     (unsigned)operation_outcome.stillness_milliseconds);
            if (!pending_item->stillness_milliseconds) {
                *pending_item = operation_outcome;
            } else {
                ESP_LOGE(LOG_SOURCE, "Aviso adicional sin espacio en la cola");
            }
        } else if (earlier_value != FALL_DETECTION_CHECKING_STILLNESS &&
                   detector->state == FALL_DETECTION_CHECKING_STILLNESS) {
            ESP_LOGI(LOG_SOURCE, "Movimiento rapido, comprobando quietud");
        }
    }
}

static void fall_detection_task(void *callback_argument) {
    i2c_master_bus_handle_t bus = NULL;
    fall_detector_t detector;
    initialize_fall_detection(&detector);
    const bool interrupt_pin_ready = prepare_interrupt_pin();

    bool started = false;
    bool interrupt_enabled = false;
    unsigned valid_batch_count = 0;
    int64_t last_reading_milliseconds = 0;
    int64_t fast_capture_until_milliseconds = 0;
    fall_result_t pending_item = {0};
    int64_t alert_retry_milliseconds = 0;

    for (;;) {
        if (!started) {
            const esp_err_t error_result = initialize_sensor(&bus);
            if (error_result != ESP_OK) {
                ESP_LOGW(LOG_SOURCE, "MPU6050 sin comunicacion: %s", esp_err_to_name(error_result));
            } else {
                started = true;
                last_reading_milliseconds = esp_timer_get_time() / 1000;
                if (interrupt_pin_ready) {
                    const esp_err_t movement = mpu6050_enable_movement_interrupt();
                    interrupt_enabled = movement == ESP_OK;
                    if (interrupt_enabled) {
                        ESP_LOGI(LOG_SOURCE, "INT preparada. Revision de respaldo cada %d ms",
                                 BACKUP_SAMPLE_QUEUE_POLL_MILLISECONDS);
                    } else {
                        ESP_LOGW(LOG_SOURCE, "INT del sensor no disponible: %s", esp_err_to_name(movement));
                    }
                }
            }
        }

        const int64_t current_instant_milliseconds = esp_timer_get_time() / 1000;
        if (started) {
            mpu6050_reading_t samples[MPU6050_MAXIMUM_BATCH_SIZE];
            size_t quantity;
            esp_err_t error_result = mpu6050_read_sample_queue(samples, &quantity);
            if (error_result == ESP_OK && !quantity &&
                current_instant_milliseconds - last_reading_milliseconds >
                    MAXIMUM_TIME_WITHOUT_SAMPLES_MILLISECONDS) {
                error_result = ESP_ERR_TIMEOUT;
            }
            if (error_result != ESP_OK) {
                atomic_store(&sensor_operational, false);
                valid_batch_count = 0;
                mark_fall_samples_missing(&detector);
                ESP_LOGW(LOG_SOURCE, "Muestras perdidas: %s", esp_err_to_name(error_result));
                if (error_result != ESP_ERR_INVALID_SIZE) {
                    started = false;
                    mpu6050_close();
                    i2c_master_bus_reset(bus);
                }
            } else if (quantity) {
                last_reading_milliseconds = current_instant_milliseconds;
                bool valid_batch = false;
                for (size_t i = 0; i < quantity; ++i) {
                    const mpu6050_reading_t *m = &samples[i];
                    valid_batch |= m->acceleration_x || m->acceleration_y || m->acceleration_z ||
                                   m->angular_speed_x || m->angular_speed_y || m->angular_speed_z;
                }
                if (!valid_batch) {
                    valid_batch_count = 0;
                    atomic_store(&sensor_operational, false);
                    mark_fall_samples_missing(&detector);
                } else if (valid_batch_count < 3) {
                    if (++valid_batch_count == 3) {
                        atomic_store(&sensor_operational, true);
                        ESP_LOGI(LOG_SOURCE, "Captura activa");
                    }
                } else {
                    process_sample_batch(&detector, samples, quantity, current_instant_milliseconds,
                                         &pending_item);
                }
            }
        }

        if (pending_item.stillness_milliseconds && current_instant_milliseconds >= alert_retry_milliseconds) {
            const esp_err_t error_result = record_fall_alert(&pending_item);
            if (error_result == ESP_OK) {
                pending_item.stillness_milliseconds = 0;
            } else {
                ESP_LOGE(LOG_SOURCE, "Aviso pendiente de guardar: %s", esp_err_to_name(error_result));
                alert_retry_milliseconds = current_instant_milliseconds + SENSOR_RETRY_MILLISECONDS;
            }
        }

        if (atomic_load(&firmware_update_restart) && !pending_item.stillness_milliseconds &&
            !detector.fast_sample_count && detector.state != FALL_DETECTION_CHECKING_STILLNESS) {
            ESP_LOGI(LOG_SOURCE, "Reiniciando para aplicar la OTA");
            esp_restart();
        }

        const bool use_movement_interrupt = started && interrupt_enabled && valid_batch_count >= 3 &&
                                            !detector.fast_sample_count &&
                                            detector.state != FALL_DETECTION_CHECKING_STILLNESS &&
                                            current_instant_milliseconds >= fast_capture_until_milliseconds;
        uint32_t delay_milliseconds = started ? SAMPLE_QUEUE_POLL_MILLISECONDS : SENSOR_RETRY_MILLISECONDS;
        if (use_movement_interrupt)
            delay_milliseconds = BACKUP_SAMPLE_QUEUE_POLL_MILLISECONDS;
        if (wait_for_samples(delay_milliseconds, use_movement_interrupt)) {
            ESP_LOGD(LOG_SOURCE, "Despertar por INT del MPU6050");
            fast_capture_until_milliseconds =
                esp_timer_get_time() / 1000 + CAPTURE_AFTER_INTERRUPT_MILLISECONDS;
        }
    }
}

void start_fall_detector(void) {
    ESP_ERROR_CHECK(
        xTaskCreate(fall_detection_task, "caida", 4096, NULL, 5, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
