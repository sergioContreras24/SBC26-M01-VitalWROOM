#include "fall_detection.h"
#include <math.h>

#define MOVEMENT_ACCELERATION_IN_GRAVITY_UNITS 0.65f
#define MOVEMENT_ROTATION_DEGREES_PER_SECOND 180.0f
#define MINIMUM_MOVEMENT_SAMPLES 2
#define MINIMUM_IMPACT_IN_GRAVITY_UNITS 3.0f
#define IMPACT_WINDOW_MILLISECONDS 1000
#define STILLNESS_ACCELERATION_IN_GRAVITY_UNITS 0.25f
#define STILLNESS_GRAVITY_CHANGE_LIMIT 0.20f
#define STILLNESS_ROTATION_DEGREES_PER_SECOND 22.0f
#define MINIMUM_STILLNESS_MILLISECONDS 2500
#define STILLNESS_WINDOW_MILLISECONDS 6500
#define COOLDOWN_MILLISECONDS 3000

#define GRAVITY_FILTER_WEIGHT 0.04f

void initialize_fall_detection(fall_detector_t *fall_detector) {
    *fall_detector = (fall_detector_t){.last_sample_milliseconds = -1, .still_since_milliseconds = -1};
}

void mark_fall_samples_missing(fall_detector_t *fall_detector) {
    if (fall_detector->state != FALL_DETECTION_COOLDOWN) {
        initialize_fall_detection(fall_detector);
    } else {
        fall_detector->last_sample_milliseconds = -1;
    }
}

bool process_fall_sample(fall_detector_t *fall_detector, const mpu6050_reading_t *motion_reading,
                         int64_t sample_time_milliseconds, fall_result_t *operation_outcome) {
    if (fall_detector->last_sample_milliseconds >= 0 &&
        (sample_time_milliseconds <= fall_detector->last_sample_milliseconds ||
         sample_time_milliseconds - fall_detector->last_sample_milliseconds >
             MAXIMUM_FALL_SAMPLE_GAP_MILLISECONDS)) {
        mark_fall_samples_missing(fall_detector);
    }
    if (fall_detector->last_sample_milliseconds < 0) {
        fall_detector->gravity_x = motion_reading->acceleration_x;
        fall_detector->gravity_y = motion_reading->acceleration_y;
        fall_detector->gravity_z = motion_reading->acceleration_z;
    }
    fall_detector->last_sample_milliseconds = sample_time_milliseconds;

    const float dynamic_acceleration_x = motion_reading->acceleration_x - fall_detector->gravity_x;
    const float dynamic_acceleration_y = motion_reading->acceleration_y - fall_detector->gravity_y;
    const float dynamic_acceleration_z = motion_reading->acceleration_z - fall_detector->gravity_z;
    const float dynamic_acceleration_squared = dynamic_acceleration_x * dynamic_acceleration_x +
                                               dynamic_acceleration_y * dynamic_acceleration_y +
                                               dynamic_acceleration_z * dynamic_acceleration_z;
    const float rotation_speed_squared = motion_reading->angular_speed_x * motion_reading->angular_speed_x +
                                         motion_reading->angular_speed_y * motion_reading->angular_speed_y +
                                         motion_reading->angular_speed_z * motion_reading->angular_speed_z;
    const float acceleration_squared = motion_reading->acceleration_x * motion_reading->acceleration_x +
                                       motion_reading->acceleration_y * motion_reading->acceleration_y +
                                       motion_reading->acceleration_z * motion_reading->acceleration_z;
    fall_detector->gravity_x += dynamic_acceleration_x * GRAVITY_FILTER_WEIGHT;
    fall_detector->gravity_y += dynamic_acceleration_y * GRAVITY_FILTER_WEIGHT;
    fall_detector->gravity_z += dynamic_acceleration_z * GRAVITY_FILTER_WEIGHT;

    if (fall_detector->state == FALL_DETECTION_COOLDOWN) {
        if (sample_time_milliseconds >= fall_detector->cooldown_until_milliseconds)
            fall_detector->state = FALL_DETECTION_WAITING_FOR_MOVEMENT;
        return false;
    }

    if (fall_detector->state == FALL_DETECTION_CHECKING_STILLNESS) {
        const int64_t milliseconds_since_movement =
            sample_time_milliseconds - fall_detector->movement_time_milliseconds;
        if (milliseconds_since_movement <= IMPACT_WINDOW_MILLISECONDS &&
            acceleration_squared > fall_detector->peak_acceleration_squared) {
            fall_detector->peak_acceleration_squared = acceleration_squared;
        }
        const bool impact_detected = fall_detector->peak_acceleration_squared >=
                                     MINIMUM_IMPACT_IN_GRAVITY_UNITS * MINIMUM_IMPACT_IN_GRAVITY_UNITS;
        if (milliseconds_since_movement > STILLNESS_WINDOW_MILLISECONDS ||
            (milliseconds_since_movement > IMPACT_WINDOW_MILLISECONDS && !impact_detected)) {
            fall_detector->state = FALL_DETECTION_WAITING_FOR_MOVEMENT;
            fall_detector->fast_sample_count = 0;
            return false;
        }

        const bool still = dynamic_acceleration_squared <= STILLNESS_ACCELERATION_IN_GRAVITY_UNITS *
                                                               STILLNESS_ACCELERATION_IN_GRAVITY_UNITS &&
                           rotation_speed_squared <= STILLNESS_ROTATION_DEGREES_PER_SECOND *
                                                         STILLNESS_ROTATION_DEGREES_PER_SECOND &&
                           acceleration_squared >=
                               (1 - STILLNESS_GRAVITY_CHANGE_LIMIT) * (1 - STILLNESS_GRAVITY_CHANGE_LIMIT) &&
                           acceleration_squared <=
                               (1 + STILLNESS_GRAVITY_CHANGE_LIMIT) * (1 + STILLNESS_GRAVITY_CHANGE_LIMIT);
        if (!still) {
            fall_detector->still_since_milliseconds = -1;
            return false;
        }
        if (fall_detector->still_since_milliseconds < 0)
            fall_detector->still_since_milliseconds = sample_time_milliseconds;
        if (!impact_detected || sample_time_milliseconds - fall_detector->still_since_milliseconds <
                                    MINIMUM_STILLNESS_MILLISECONDS)
            return false;

        *operation_outcome = (fall_result_t){
            .peak_impact_in_gravity_units = sqrtf(fall_detector->peak_acceleration_squared),
            .stillness_milliseconds =
                (uint32_t)(sample_time_milliseconds - fall_detector->still_since_milliseconds),
        };
        fall_detector->state = FALL_DETECTION_COOLDOWN;
        fall_detector->cooldown_until_milliseconds = sample_time_milliseconds + COOLDOWN_MILLISECONDS;
        fall_detector->fast_sample_count = 0;
        return true;
    }

    const bool fast_movement =
        dynamic_acceleration_squared >=
            MOVEMENT_ACCELERATION_IN_GRAVITY_UNITS * MOVEMENT_ACCELERATION_IN_GRAVITY_UNITS ||
        rotation_speed_squared >= MOVEMENT_ROTATION_DEGREES_PER_SECOND * MOVEMENT_ROTATION_DEGREES_PER_SECOND;
    if (!fast_movement) {
        fall_detector->fast_sample_count = 0;
        return false;
    }
    if (!fall_detector->fast_sample_count ||
        acceleration_squared > fall_detector->peak_acceleration_squared) {
        fall_detector->peak_acceleration_squared = acceleration_squared;
    }
    if (++fall_detector->fast_sample_count >= MINIMUM_MOVEMENT_SAMPLES) {
        fall_detector->state = FALL_DETECTION_CHECKING_STILLNESS;
        fall_detector->movement_time_milliseconds = sample_time_milliseconds;
        fall_detector->still_since_milliseconds = -1;
    }
    return false;
}
