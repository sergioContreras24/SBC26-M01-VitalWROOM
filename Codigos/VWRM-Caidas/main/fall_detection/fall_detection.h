#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "motion_sample.h"

#define MAXIMUM_FALL_SAMPLE_GAP_MILLISECONDS 30

typedef struct {
    float peak_impact_in_gravity_units;
    uint32_t stillness_milliseconds;
} fall_result_t;

typedef enum {
    FALL_DETECTION_WAITING_FOR_MOVEMENT,
    FALL_DETECTION_CHECKING_STILLNESS,
    FALL_DETECTION_COOLDOWN,
} fall_state_t;

typedef struct {
    fall_state_t state;
    int64_t last_sample_milliseconds;
    int64_t movement_time_milliseconds;
    int64_t still_since_milliseconds;
    int64_t cooldown_until_milliseconds;
    float gravity_x, gravity_y, gravity_z;
    float peak_acceleration_squared;
    unsigned fast_sample_count;
} fall_detector_t;

void initialize_fall_detection(fall_detector_t *detector);
void mark_fall_samples_missing(fall_detector_t *detector);
bool process_fall_sample(fall_detector_t *detector, const mpu6050_reading_t *sample, int64_t measured_time_milliseconds,
                         fall_result_t *operation_outcome);
