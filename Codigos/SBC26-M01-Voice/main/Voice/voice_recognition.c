#include "voice_recognition.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static float window[AUDIO_SAMPLES_PER_FRAME], sine[AUDIO_SAMPLES_PER_FRAME / 2],
    cosine[AUDIO_SAMPLES_PER_FRAME / 2];
static float real[AUDIO_SAMPLES_PER_FRAME], imaginary_components[AUDIO_SAMPLES_PER_FRAME];
static uint8_t reversed_indices[AUDIO_SAMPLES_PER_FRAME];

void initialize_spectrum(void) {
    for (unsigned i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i) {
        float angle = 6.283185307f * i / AUDIO_SAMPLES_PER_FRAME;
        window[i] = 0.5f - 0.5f * cosf(angle);
        if (i < AUDIO_SAMPLES_PER_FRAME / 2) {
            sine[i] = -sinf(angle);
            cosine[i] = cosf(angle);
        }
        unsigned j = i, reversed_index = 0;
        for (int k = 1; k < AUDIO_SAMPLES_PER_FRAME; k *= 2, j >>= 1)
            reversed_index = (reversed_index << 1) | (j & 1);
        reversed_indices[i] = reversed_index;
    }
}

void calculate_spectrum(const int16_t *pcm, uint8_t output[FREQUENCY_BAND_COUNT]) {
    for (int i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i) {
        real[reversed_indices[i]] = pcm[i] * window[i];
        imaginary_components[reversed_indices[i]] = 0;
    }
    for (int transform_window_size = 2; transform_window_size <= AUDIO_SAMPLES_PER_FRAME;
         transform_window_size *= 2) {
        int half = transform_window_size / 2;
        for (int window_start = 0; window_start < AUDIO_SAMPLES_PER_FRAME;
             window_start += transform_window_size) {
            for (int k = 0; k < half; ++k) {
                int first_index = window_start + k, second_index = first_index + half,
                    coefficient_index = k * (AUDIO_SAMPLES_PER_FRAME / transform_window_size);
                float real_product = real[second_index] * cosine[coefficient_index] -
                                     imaginary_components[second_index] * sine[coefficient_index];
                float imaginary_product = real[second_index] * sine[coefficient_index] +
                                          imaginary_components[second_index] * cosine[coefficient_index];
                real[second_index] = real[first_index] - real_product;
                imaginary_components[second_index] = imaginary_components[first_index] - imaginary_product;
                real[first_index] += real_product;
                imaginary_components[first_index] += imaginary_product;
            }
        }
    }
    static const int limit[FREQUENCY_BAND_COUNT + 1] = {2, 4, 6, 9, 12, 16, 21, 28, 37, 49, 64};
    float frequency_band_levels[FREQUENCY_BAND_COUNT], peak = 0;
    for (int band_index = 0; band_index < FREQUENCY_BAND_COUNT; ++band_index) {
        float energy = 0;
        for (int k = limit[band_index]; k < limit[band_index + 1]; ++k)
            energy += real[k] * real[k] + imaginary_components[k] * imaginary_components[k];
        frequency_band_levels[band_index] =
            10 * log10f(1 + energy / (limit[band_index + 1] - limit[band_index]));
        peak = fmaxf(peak, frequency_band_levels[band_index]);
    }
    for (int band_index = 0; band_index < FREQUENCY_BAND_COUNT; ++band_index)
        output[band_index] = (uint8_t)lroundf(fminf(48, peak - frequency_band_levels[band_index]));
}

float dynamic_time_warping_distance(const recorded_word_t *first_word, const recorded_word_t *second_word) {
    int first_word_frame_count = first_word->length, second_word_frame_count = second_word->length;
    if (first_word_frame_count < MINIMUM_AUDIO_FRAMES || second_word_frame_count < MINIMUM_AUDIO_FRAMES ||
        first_word_frame_count > MAXIMUM_AUDIO_FRAMES || second_word_frame_count > MAXIMUM_AUDIO_FRAMES ||
        first_word_frame_count * 10 > second_word_frame_count * 18 ||
        second_word_frame_count * 10 > first_word_frame_count * 18)
        return INFINITY;

    float rows[2][MAXIMUM_AUDIO_FRAMES + 1];
    for (int j = 0; j <= second_word_frame_count; ++j)
        rows[0][j] = INFINITY;
    rows[0][0] = 0;
    for (int i = 1; i <= first_word_frame_count; ++i) {
        float *current_row = rows[i % 2], *previous_row = rows[1 - i % 2];
        current_row[0] = INFINITY;
        for (int j = 1; j <= second_word_frame_count; ++j) {
            if (abs(i * second_word_frame_count - j * first_word_frame_count) >
                (first_word_frame_count * second_word_frame_count) / 4 + second_word_frame_count) {
                current_row[j] = INFINITY;
                continue;
            }
            int sum = 0;
            for (int k = 0; k < FREQUENCY_BAND_COUNT; ++k)
                sum += abs((int)first_word->frequency_band[i - 1][k] - second_word->frequency_band[j - 1][k]);
            float frame_distance = (float)sum / FREQUENCY_BAND_COUNT;
            current_row[j] = fminf(previous_row[j - 1] + 2 * frame_distance,
                                   fminf(previous_row[j], current_row[j - 1]) + frame_distance);
        }
    }

    int ending_distance = 0;
    for (int offset_from_end = 1; offset_from_end <= 4; ++offset_from_end)
        for (int k = 0; k < FREQUENCY_BAND_COUNT; ++k)
            ending_distance +=
                abs((int)first_word->frequency_band[first_word_frame_count - offset_from_end][k] -
                    second_word->frequency_band[second_word_frame_count - offset_from_end][k]);
    return 0.85f * rows[first_word_frame_count % 2][second_word_frame_count] /
               (first_word_frame_count + second_word_frame_count) +
           0.15f * ending_distance / (4 * FREQUENCY_BAND_COUNT);
}

float model_threshold(const recorded_word_t training_samples[TRAINING_EXAMPLE_COUNT]) {
    float first_pair_distance = dynamic_time_warping_distance(&training_samples[0], &training_samples[1]);
    float second_pair_distance = dynamic_time_warping_distance(&training_samples[1], &training_samples[2]);
    float third_pair_distance = dynamic_time_warping_distance(&training_samples[0], &training_samples[2]);
    float sample_median = fmaxf(fminf(first_pair_distance, second_pair_distance),
                                fminf(fmaxf(first_pair_distance, second_pair_distance), third_pair_distance));
    return fminf(5.8f, fmaxf(3.0f, sample_median + 1.25f));
}

int recognize_word(const recorded_word_t *speech_sample,
                   const recorded_word_t voice_models[][TRAINING_EXAMPLE_COUNT],
                   const float *model_thresholds, int command_class_count, int *closest_match_output,
                   float *best_score_output, float *second_score_output) {
    float best_score = INFINITY, second_score = INFINITY;
    int id = -1;
    for (int i = 0; i < command_class_count; ++i) {
        float first_score = INFINITY, next_score = INFINITY;
        for (int j = 0; j < TRAINING_EXAMPLE_COUNT; ++j) {
            float example_distance = dynamic_time_warping_distance(speech_sample, &voice_models[i][j]);
            if (example_distance < first_score) {
                next_score = first_score;
                first_score = example_distance;
            } else if (example_distance < next_score)
                next_score = example_distance;
        }
        float score = (first_score + next_score) / 2;
        if (score < best_score) {
            second_score = best_score;
            best_score = score;
            id = i;
        } else if (score < second_score)
            second_score = score;
    }

    if (closest_match_output)
        *closest_match_output = id;
    if (best_score_output)
        *best_score_output = best_score;
    if (second_score_output)
        *second_score_output = second_score;
    return id >= 0 && best_score <= model_thresholds[id] && best_score + COMMAND_SCORE_MARGIN < second_score
               ? id
               : -1;
}
