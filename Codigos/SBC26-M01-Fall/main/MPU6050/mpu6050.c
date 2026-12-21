#include "mpu6050.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SAMPLE_QUEUE_BYTES_PER_SAMPLE 12
#define SAMPLE_QUEUE_CAPACITY_BYTES 1024
#define MOTION_SENSOR_TIMEOUT_MILLISECONDS 45
#define INTERRUPT_STATUS_OVERFLOW 0x10
#define WHO_AM_I_MPU6050 0x68
#define WHO_AM_I_ICM20689 0x98
#define ICM20689_ACCEL_CONFIG2 0x1D
#define ICM20689_ACCEL_DLPF_44HZ 0x03
#define INTERRUPT_PIN_LATCH_SETTING 0x20
#define MPU6050_MOVEMENT_INTERRUPT 0x40
#define ICM20689_MOVEMENT_INTERRUPT 0xE0
#define MPU6050_INTERRUPT_THRESHOLD 100
#define MPU6050_INTERRUPT_DURATION_MILLISECONDS 5
#define ICM20689_INTERRUPT_THRESHOLD 35

static const char *LOG_SOURCE = "MPU6050";
static i2c_master_dev_handle_t motion_sensor_device;
static bool use_icm20689_profile;

static esp_err_t write_data(uint8_t register_address, uint8_t extracted_value) {
    const uint8_t payload[] = {register_address, extracted_value};
    return i2c_master_transmit(motion_sensor_device, payload, sizeof(payload),
                               MOTION_SENSOR_TIMEOUT_MILLISECONDS);
}

static esp_err_t read_data(uint8_t register_address, uint8_t *read_buffer, size_t requested_byte_count) {
    return i2c_master_transmit_receive(motion_sensor_device, &register_address, 1, read_buffer,
                                       requested_byte_count, MOTION_SENSOR_TIMEOUT_MILLISECONDS);
}

esp_err_t mpu6050_close(void) {
    if (!motion_sensor_device)
        return ESP_OK;
    esp_err_t error_result = i2c_master_bus_rm_device(motion_sensor_device);
    if (error_result == ESP_OK)
        motion_sensor_device = NULL;
    return error_result;
}

static esp_err_t reset_sample_queue(void) {
    esp_err_t error_result = write_data(0x6A, 0x00);
    if (error_result == ESP_OK)
        error_result = write_data(0x6A, 0x04);
    if (error_result == ESP_OK)
        error_result = write_data(0x6A, 0x40);
    return error_result;
}

esp_err_t mpu6050_enable_movement_interrupt(void) {
    if (!motion_sensor_device)
        return ESP_ERR_INVALID_STATE;

    esp_err_t error_result;
    if (use_icm20689_profile) {

        uint8_t threshold;
        error_result = write_data(0x1F, ICM20689_INTERRUPT_THRESHOLD);
        if (error_result == ESP_OK)
            error_result = read_data(0x1F, &threshold, 1);
        if (error_result == ESP_OK && threshold != ICM20689_INTERRUPT_THRESHOLD) {
            for (uint8_t register_address = 0x20; error_result == ESP_OK && register_address <= 0x22;
                 ++register_address) {
                error_result = write_data(register_address, ICM20689_INTERRUPT_THRESHOLD);
                if (error_result == ESP_OK)
                    error_result = read_data(register_address, &threshold, 1);
                if (error_result == ESP_OK && threshold != ICM20689_INTERRUPT_THRESHOLD)
                    error_result = ESP_ERR_INVALID_RESPONSE;
            }
        }
        if (error_result == ESP_OK)
            error_result = write_data(0x69, 0xC0);
    } else {
        error_result = write_data(0x1F, MPU6050_INTERRUPT_THRESHOLD);
        if (error_result == ESP_OK)
            error_result = write_data(0x20, MPU6050_INTERRUPT_DURATION_MILLISECONDS);

        if (error_result == ESP_OK)
            error_result = write_data(0x1C, 0x09);
    }

    if (error_result == ESP_OK)
        error_result = write_data(0x37, INTERRUPT_PIN_LATCH_SETTING);
    uint8_t state;
    if (error_result == ESP_OK)
        error_result = read_data(0x3A, &state, 1);
    if (error_result == ESP_OK) {
        const uint8_t movement =
            use_icm20689_profile ? ICM20689_MOVEMENT_INTERRUPT : MPU6050_MOVEMENT_INTERRUPT;

        error_result = write_data(0x38, movement);
    }
    return error_result;
}

esp_err_t mpu6050_initialize(i2c_master_bus_handle_t bus) {
    if (!bus)
        return ESP_ERR_INVALID_ARG;
    esp_err_t error_result = mpu6050_close();
    if (error_result != ESP_OK)
        return error_result;

    esp_err_t last_error = ESP_ERR_NOT_FOUND;
    uint8_t who = 0;
    uint8_t address;
    for (address = 0x68; address <= 0x69; ++address) {
        error_result = i2c_master_probe(bus, address, MOTION_SENSOR_TIMEOUT_MILLISECONDS);
        if (error_result == ESP_OK) {
            const i2c_device_config_t settings_value = {
                .dev_addr_length = I2C_ADDR_BIT_LEN_7,
                .device_address = address,
                .scl_speed_hz = 100000,
            };
            error_result = i2c_master_bus_add_device(bus, &settings_value, &motion_sensor_device);
            if (error_result != ESP_OK)
                return error_result;
            error_result = read_data(0x75, &who, 1);
            if (error_result == ESP_OK) {
                if ((who & 0x7E) == WHO_AM_I_MPU6050 || who == WHO_AM_I_ICM20689)
                    break;
                ESP_LOGW(LOG_SOURCE, "I2C 0x%02X: WHO_AM_I 0x%02X sin perfil de sensor", (unsigned)address,
                         (unsigned)who);
                error_result = ESP_ERR_INVALID_RESPONSE;
            } else {
                ESP_LOGW(LOG_SOURCE, "I2C 0x%02X: lectura WHO_AM_I: %s", (unsigned)address,
                         esp_err_to_name(error_result));
            }
            esp_err_t closure = mpu6050_close();
            if (closure != ESP_OK)
                return closure;
        }
        if (error_result != ESP_ERR_NOT_FOUND)
            last_error = error_result;
    }
    if (!motion_sensor_device)
        return last_error;
    const bool icm20689 = who == WHO_AM_I_ICM20689;
    error_result = write_data(0x6B, 0x80);
    if (error_result == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(100));
        error_result = write_data(0x6B, 0x01);
    }
    if (error_result == ESP_OK && icm20689) {

        vTaskDelay(pdMS_TO_TICKS(50));
        error_result = write_data(ICM20689_ACCEL_CONFIG2, ICM20689_ACCEL_DLPF_44HZ);
        if (error_result == ESP_OK) {
            uint8_t filter_state;
            error_result = read_data(ICM20689_ACCEL_CONFIG2, &filter_state, 1);
            if (error_result == ESP_OK && (filter_state & 0x0F) != ICM20689_ACCEL_DLPF_44HZ) {
                ESP_LOGE(LOG_SOURCE, "I2C 0x%02X: filtro ICM-20689 no se aplico (0x%02X)", (unsigned)address,
                         (unsigned)filter_state);
                error_result = ESP_ERR_INVALID_RESPONSE;
            }
        }
    }
    static const uint8_t registers[][2] = {
        {0x6C, 0x00}, {0x1A, 0x03}, {0x19, 9}, {0x1C, 0x08}, {0x1B, 0x08}, {0x38, INTERRUPT_STATUS_OVERFLOW},
        {0x23, 0x78},
    };
    for (size_t i = 0; error_result == ESP_OK && i < sizeof(registers) / sizeof(registers[0]); ++i) {
        error_result = write_data(registers[i][0], registers[i][1]);
    }
    if (error_result == ESP_OK)
        error_result = reset_sample_queue();
    if (error_result == ESP_OK) {
        use_icm20689_profile = icm20689;
        ESP_LOGI(LOG_SOURCE, "Perfil %s en I2C 0x%02X, WHO_AM_I=0x%02X, FIFO a 100 Hz",
                 icm20689 ? "ICM-20689" : "MPU6050", (unsigned)address, (unsigned)who);
    } else {
        esp_err_t closure = mpu6050_close();
        if (closure != ESP_OK)
            ESP_LOGW(LOG_SOURCE, "Cierre I2C: %s", esp_err_to_name(closure));
    }
    return error_result;
}

static int16_t signed_sample(const uint8_t *b) {
    return (int16_t)(((uint16_t)b[0] << 8) | b[1]);
}

esp_err_t mpu6050_read_sample_queue(mpu6050_reading_t samples[MPU6050_MAXIMUM_BATCH_SIZE], size_t *quantity) {
    if (!samples || !quantity)
        return ESP_ERR_INVALID_ARG;
    *quantity = 0;
    if (!motion_sensor_device)
        return ESP_ERR_INVALID_STATE;
    uint8_t control, state, counter[2];
    esp_err_t error_result = read_data(0x6A, &control, 1);
    if (error_result != ESP_OK)
        return error_result;
    if (!(control & 0x40))
        return ESP_ERR_INVALID_STATE;
    if ((error_result = read_data(0x3A, &state, 1)) != ESP_OK)
        return error_result;
    if ((error_result = read_data(0x72, counter, sizeof(counter))) != ESP_OK)
        return error_result;
    size_t bytes = ((size_t)counter[0] << 8) | counter[1];
    if ((state & INTERRUPT_STATUS_OVERFLOW) || bytes >= SAMPLE_QUEUE_CAPACITY_BYTES ||
        bytes / SAMPLE_QUEUE_BYTES_PER_SAMPLE > MPU6050_MAXIMUM_BATCH_SIZE) {
        error_result = reset_sample_queue();
        return error_result == ESP_OK ? ESP_ERR_INVALID_SIZE : error_result;
    }
    size_t requested_byte_count = bytes / SAMPLE_QUEUE_BYTES_PER_SAMPLE;
    if (!requested_byte_count)
        return ESP_OK;
    uint8_t read_buffer[SAMPLE_QUEUE_BYTES_PER_SAMPLE * MPU6050_MAXIMUM_BATCH_SIZE];
    error_result = read_data(0x74, read_buffer, requested_byte_count * SAMPLE_QUEUE_BYTES_PER_SAMPLE);
    if (error_result != ESP_OK)
        return error_result;

    for (size_t i = 0; i < requested_byte_count; ++i) {
        const uint8_t *b = read_buffer + i * SAMPLE_QUEUE_BYTES_PER_SAMPLE;
        samples[i] = (mpu6050_reading_t){
            .acceleration_x = signed_sample(b) / 8192.0f,
            .acceleration_y = signed_sample(b + 2) / 8192.0f,
            .acceleration_z = signed_sample(b + 4) / 8192.0f,
            .angular_speed_x = signed_sample(b + 6) / 65.5f,
            .angular_speed_y = signed_sample(b + 8) / 65.5f,
            .angular_speed_z = signed_sample(b + 10) / 65.5f,
        };
    }
    *quantity = requested_byte_count;
    return ESP_OK;
}
