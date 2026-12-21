#pragma once
#include <stdint.h>

enum {
    AUDIO_SAMPLES_PER_FRAME = 128,
    FREQUENCY_BAND_COUNT = 10,
    MAXIMUM_AUDIO_FRAMES = 100,
    MINIMUM_AUDIO_FRAMES = 11,
    TRAINING_EXAMPLE_COUNT = 3
};

typedef struct {
    uint8_t length;
    uint8_t frequency_band[MAXIMUM_AUDIO_FRAMES][FREQUENCY_BAND_COUNT];
} recorded_word_t;

void initialize_spectrum(void);
void calculate_spectrum(const int16_t *pcm, uint8_t output[FREQUENCY_BAND_COUNT]);
float dynamic_time_warping_distance(const recorded_word_t *first_word, const recorded_word_t *second_word);
float model_threshold(const recorded_word_t training_examples[TRAINING_EXAMPLE_COUNT]);

int recognize_word(const recorded_word_t *speech_sample,
                   const recorded_word_t voice_models[][TRAINING_EXAMPLE_COUNT],
                   const float *model_thresholds, int command_class_count, int *closest_match_output,
                   float *best_score_output, float *second_score_output);

#define COMMAND_SCORE_MARGIN 1.0f
