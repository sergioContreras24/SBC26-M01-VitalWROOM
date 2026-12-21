#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "motion_sample.h"
#include "driver/i2c_master.h"

#define MPU6050_SAMPLE_PERIOD_MILLISECONDS 10
#define MPU6050_MAXIMUM_BATCH_SIZE 32

esp_err_t mpu6050_initialize(i2c_master_bus_handle_t bus);
esp_err_t mpu6050_close(void);

esp_err_t mpu6050_enable_movement_interrupt(void);

esp_err_t mpu6050_read_sample_queue(mpu6050_reading_t samples[MPU6050_MAXIMUM_BATCH_SIZE], size_t *quantity);
