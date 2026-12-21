#include "voice.h"
#include "voice_recognition.h"
#include "MQTT.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { CHIP_SELECT_PIN = 27, MICROPHONE_CLOCK_PIN = 18, MICROPHONE_DATA_PIN = 19, BUZZER_PIN = 25 };

enum { DIRECT_MEMORY_ACCESS_BLOCK_COUNT = 4, END_SILENCE_FRAME_COUNT = 10, FRAMES_TO_IGNORE = 35 };

static const char *LOG_SOURCE = "VOZ";

static const struct {
    char key_pressed;
    const char *command_name;
    bool pending_alert;
} voice_commands[] = {
    {'a', "ayuda", true},
    {'r', "recordatorio", false},
};

#define COMMAND_CLASS_COUNT (sizeof(voice_commands) / sizeof(voice_commands[0]))

static recorded_word_t voice_models[COMMAND_CLASS_COUNT][TRAINING_EXAMPLE_COUNT],
    new_examples[TRAINING_EXAMPLE_COUNT], current_word;
static float model_thresholds[COMMAND_CLASS_COUNT];
static esp_timer_handle_t buzzer_stop_timer;
static uint32_t overflow_count;
static int training_command_index = -1, repetition_count, silent_frame_count, ignored_frame_count;
static bool discard_recording;
static float background_noise = 4;
static nvs_handle_t bluetooth_memory;
static i2s_chan_handle_t transmitter_channel, receiver_channel;
static bool transmitter_enabled, receiver_enabled;
static uint32_t audio_block[AUDIO_SAMPLES_PER_FRAME][2];
static int16_t audio_samples[AUDIO_SAMPLES_PER_FRAME];
static QueueHandle_t event_queue;

static bool IRAM_ATTR overflow_detected(i2s_chan_handle_t channel, i2s_event_data_t *received_event,
                                        void *handler_context) {
    __atomic_add_fetch(&overflow_count, 1, __ATOMIC_RELAXED);
    return false;
}

static void turn_off_buzzer(void *callback_argument) {
    gpio_set_level(BUZZER_PIN, 0);
}

static esp_err_t initialize_microphone(void) {
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = DIRECT_MEMORY_ACCESS_BLOCK_COUNT;
    channel.dma_frame_num = AUDIO_SAMPLES_PER_FRAME;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, &transmitter_channel, &receiver_channel), LOG_SOURCE,
                        "Reservar DMA");
    i2s_std_config_t settings_value = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(8000),
        .slot_cfg = I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.mclk = I2S_GPIO_UNUSED,
                     .bclk = I2S_GPIO_UNUSED,
                     .ws = CHIP_SELECT_PIN,
                     .dout = MICROPHONE_CLOCK_PIN,
                     .din = MICROPHONE_DATA_PIN},
    };
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(transmitter_channel, &settings_value), LOG_SOURCE,
                        "Temporizacion");
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(receiver_channel, &settings_value), LOG_SOURCE, "Entrada");
    i2s_event_callbacks_t timer_callback_function = {.on_recv_q_ovf = overflow_detected};
    ESP_RETURN_ON_ERROR(i2s_channel_register_event_callback(receiver_channel, &timer_callback_function, NULL),
                        LOG_SOURCE, "Monitor DMA");
    for (int i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i) {
        audio_block[i][0] = 0xaaaaaaaau;
        audio_block[i][1] = 0xffffffffu;
    }
    for (int i = 0; i < DIRECT_MEMORY_ACCESS_BLOCK_COUNT; ++i) {
        size_t byte_count;
        ESP_RETURN_ON_ERROR(
            i2s_channel_preload_data(transmitter_channel, audio_block, sizeof audio_block, &byte_count),
            LOG_SOURCE, "Patron SPI");
        ESP_RETURN_ON_FALSE(byte_count == sizeof audio_block, ESP_FAIL, LOG_SOURCE, "Patron SPI incompleto");
    }
    ESP_RETURN_ON_ERROR(i2s_channel_enable(transmitter_channel), LOG_SOURCE, "Reloj SPI");
    transmitter_enabled = true;
    ESP_RETURN_ON_ERROR(i2s_channel_enable(receiver_channel), LOG_SOURCE, "Captura SPI");
    receiver_enabled = true;
    return ESP_OK;
}

static unsigned convert_sample(uint32_t bits) {

    unsigned sample = 0;
    for (int bit = 23; bit >= 1; bit -= 2)
        sample = (sample << 1) | ((bits >> bit) & 1u);
    return sample;
}

static void load_voice_models(void) {
    for (int i = 0; i < COMMAND_CLASS_COUNT; ++i) {
        size_t byte_count = sizeof voice_models[i];
        esp_err_t error_result =
            nvs_get_blob(bluetooth_memory, voice_commands[i].command_name, voice_models[i], &byte_count);
        bool is_valid = error_result == ESP_OK && byte_count == sizeof voice_models[i];
        for (int j = 0; j < TRAINING_EXAMPLE_COUNT; ++j)
            is_valid &= voice_models[i][j].length >= MINIMUM_AUDIO_FRAMES &&
                        voice_models[i][j].length <= MAXIMUM_AUDIO_FRAMES;
        if (!is_valid)
            memset(voice_models[i], 0, sizeof voice_models[i]);
        else
            model_thresholds[i] = model_threshold(voice_models[i]);
        ESP_LOGI(LOG_SOURCE, "%s: %s (tecla %c para grabar)", voice_commands[i].command_name,
                 is_valid ? "lista" : "pendiente", voice_commands[i].key_pressed);
        if (is_valid)
            ESP_LOGI(LOG_SOURCE, "  umbral de %s: %.2f", voice_commands[i].command_name, model_thresholds[i]);
    }
}

static void operation_outcome(void) {
    if (training_command_index >= 0) {
        if (repetition_count && dynamic_time_warping_distance(&current_word, &new_examples[0]) > 9.0f) {
            ESP_LOGW(LOG_SOURCE, "Muestra diferente. Repite %s",
                     voice_commands[training_command_index].command_name);
            return;
        }
        new_examples[repetition_count++] = current_word;
        if (repetition_count < TRAINING_EXAMPLE_COUNT) {
            ESP_LOGI(LOG_SOURCE, "Di %s (%d/%d)", voice_commands[training_command_index].command_name,
                     repetition_count + 1, TRAINING_EXAMPLE_COUNT);
            return;
        }
        esp_err_t error_result =
            nvs_set_blob(bluetooth_memory, voice_commands[training_command_index].command_name, new_examples,
                         sizeof new_examples);
        if (error_result == ESP_OK)
            error_result = nvs_commit(bluetooth_memory);
        if (error_result == ESP_OK) {
            memcpy(voice_models[training_command_index], new_examples, sizeof new_examples);
            model_thresholds[training_command_index] = model_threshold(new_examples);
            ESP_LOGI(LOG_SOURCE, "%s guardada (umbral %.2f)",
                     voice_commands[training_command_index].command_name,
                     model_thresholds[training_command_index]);
        } else
            ESP_LOGE(LOG_SOURCE, "Error al guardar: %s", esp_err_to_name(error_result));
        training_command_index = -1;
        return;
    }
    for (int i = 0; i < COMMAND_CLASS_COUNT; ++i)
        if (!voice_models[i][0].length) {
            ESP_LOGW(LOG_SOURCE, "Palabra oida, pero falta grabar %s (tecla %c)",
                     voice_commands[i].command_name, voice_commands[i].key_pressed);
            return;
        }
    int closest_match;
    float best_score, second_score;
    int id = recognize_word(&current_word, voice_models, model_thresholds, COMMAND_CLASS_COUNT,
                            &closest_match, &best_score, &second_score);
    if (id < 0 && closest_match >= 0) {
        if (best_score > model_thresholds[closest_match])
            ESP_LOGW(LOG_SOURCE, "No reconocida: se parece a %s pero poco (distancia %.2f, maximo %.2f)",
                     voice_commands[closest_match].command_name, best_score, model_thresholds[closest_match]);
        else
            ESP_LOGW(
                LOG_SOURCE, "No reconocida: duda entre ordenes (%s %.2f, la otra %.2f, margen minimo %.2f)",
                voice_commands[closest_match].command_name, best_score, second_score, COMMAND_SCORE_MARGIN);
    }
    if (id >= 0) {
        ESP_LOGI(LOG_SOURCE, "Distancia %.2f (maximo %.2f)", best_score, model_thresholds[id]);
        ESP_LOGI(LOG_SOURCE, "Orden: %s", voice_commands[id].command_name);

        gpio_set_level(BUZZER_PIN, 1);
        if (esp_timer_start_once(buzzer_stop_timer, 96000) != ESP_OK)
            turn_off_buzzer(NULL);
        ignored_frame_count = FRAMES_TO_IGNORE;
        if (xQueueSend(event_queue, &id, 0) != pdTRUE)
            ESP_LOGW(LOG_SOURCE, "Cola MQTT llena: evento %s perdido", voice_commands[id].command_name);
    }
}

static void key_pressed(char c) {
    if (c >= 'A' && c <= 'Z')
        c += 'a' - 'A';
    int id = -1;
    for (int i = 0; i < COMMAND_CLASS_COUNT; ++i)
        if (c == voice_commands[i].key_pressed)
            id = i;
    if (id < 0 && c != 'x')
        return;
    training_command_index = id;
    repetition_count = silent_frame_count = current_word.length = 0;
    discard_recording = false;
    gpio_set_level(BUZZER_PIN, 0);
    ignored_frame_count = 15;
    if (id >= 0)
        ESP_LOGI(LOG_SOURCE, "Di %s (1/%d)", voice_commands[id].command_name, TRAINING_EXAMPLE_COUNT);
    else
        ESP_LOGI(LOG_SOURCE, "Grabacion cancelada");
}

static void process_audio_frame(float measured_audio_level) {
    if (ignored_frame_count) {
        --ignored_frame_count;
        return;
    }
    float threshold = fmaxf(current_word.length || discard_recording ? 5 : 9,
                            background_noise * (current_word.length || discard_recording ? 1.7f : 2.8f));
    bool sound_detected = measured_audio_level >= threshold;
    if (!sound_detected && !current_word.length && !discard_recording) {
        background_noise += 0.025f * (measured_audio_level - background_noise);
        return;
    }
    silent_frame_count = sound_detected ? 0 : silent_frame_count + 1;
    if (silent_frame_count >= END_SILENCE_FRAME_COUNT) {
        if (!discard_recording) {
            current_word.length -= END_SILENCE_FRAME_COUNT - 1;
            if (current_word.length >= MINIMUM_AUDIO_FRAMES)
                operation_outcome();
            else if (training_command_index >= 0)
                ESP_LOGW(LOG_SOURCE, "Demasiado breve, repite la palabra");
            else
                ESP_LOGI(LOG_SOURCE, "Sonido corto ignorado (%d tramas, minimo %d)", current_word.length,
                         MINIMUM_AUDIO_FRAMES);
        }
        current_word.length = silent_frame_count = 0;
        discard_recording = false;
        return;
    }

    if (discard_recording && sound_detected)
        background_noise += 0.008f * (measured_audio_level - background_noise);
    if (current_word.length == MAXIMUM_AUDIO_FRAMES) {
        if (!discard_recording)
            ESP_LOGW(LOG_SOURCE, "Sonido largo (mas de 1,6 s): espera silencio y repite");
        discard_recording = true;
    }
    if (!discard_recording)
        calculate_spectrum(audio_samples, current_word.frequency_band[current_word.length++]);
}

static void audio_task(void *callback_argument) {
    int calibration = 62;
    uint32_t lost_samples = 0;
    float noise_sum = 0;
    while (true) {
        size_t byte_count = 0;
        esp_err_t error_result =
            i2s_channel_read(receiver_channel, audio_block, sizeof audio_block, &byte_count, 200);
        uint32_t count_value = __atomic_load_n(&overflow_count, __ATOMIC_RELAXED);
        if (error_result != ESP_OK || byte_count != sizeof audio_block || count_value != lost_samples) {
            gpio_set_level(BUZZER_PIN, 0);
            current_word.length = silent_frame_count = 0;
            discard_recording = true;
            lost_samples = count_value;
            continue;
        }
        int sample_mean = 0, amplitude = 0;
        for (int i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i) {
            audio_samples[i] = convert_sample(audio_block[i][0]);
            sample_mean += audio_samples[i];
        }
        sample_mean /= AUDIO_SAMPLES_PER_FRAME;
        for (int i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i) {
            audio_samples[i] -= sample_mean;
            amplitude += abs(audio_samples[i]);
        }
        float measured_audio_level = (float)amplitude / AUDIO_SAMPLES_PER_FRAME;
        if (calibration > 0) {
            noise_sum += measured_audio_level;
            if (--calibration == 0) {
                background_noise = fmaxf(1, noise_sum / 62);
                ESP_LOGI(
                    LOG_SOURCE,
                    "Listo. Fondo %.1f, media ADC %d. Pulsa la tecla de una orden para grabarla; X cancela",
                    background_noise, sample_mean);
            }
            continue;
        }
        char c;
        while (read(STDIN_FILENO, &c, 1) == 1)
            key_pressed(c);
        process_audio_frame(measured_audio_level);
    }
}

static void event_task(void *callback_argument) {
    int id;
    while (xQueueReceive(event_queue, &id, portMAX_DELAY) == pdTRUE)
        publish_voice_telemetry(voice_commands[id].command_name, voice_commands[id].pending_alert);
}

void initialize_voice_node(void) {
    TaskHandle_t sender = NULL;
    esp_err_t error_result = nvs_open("voz_v1", NVS_READWRITE, &bluetooth_memory);
    if (error_result != ESP_OK) {
        ESP_LOGE(LOG_SOURCE, "NVS de voz: %s", esp_err_to_name(error_result));
        return;
    }
    load_voice_models();
    gpio_config_t buzzer = {.pin_bit_mask = 1ULL << BUZZER_PIN, .mode = GPIO_MODE_OUTPUT};
    error_result = gpio_config(&buzzer);
    if (error_result != ESP_OK)
        goto fallo;
    gpio_set_level(BUZZER_PIN, 0);
    const esp_timer_create_args_t timer_handle = {.callback = turn_off_buzzer, .name = "pitido"};
    error_result = esp_timer_create(&timer_handle, &buzzer_stop_timer);
    if (error_result != ESP_OK)
        goto fallo;
    initialize_spectrum();
    error_result = initialize_microphone();
    if (error_result != ESP_OK)
        goto fallo;
    event_queue = xQueueCreate(8, sizeof(int));
    error_result = ESP_ERR_NO_MEM;
    if (!event_queue || xTaskCreate(event_task, "voz_mqtt", 4096, NULL, 3, &sender) != pdPASS)
        goto fallo;
    ESP_LOGI(LOG_SOURCE, "Guarda silencio un segundo para medir el ruido de fondo");
    if (xTaskCreate(audio_task, "voz", 4608, NULL, 5, NULL) == pdPASS)
        return;
fallo:
    ESP_LOGE(LOG_SOURCE, "Detector inactivo: %s", esp_err_to_name(error_result));
    if (sender)
        vTaskDelete(sender);
    if (event_queue)
        vQueueDelete(event_queue);
    if (receiver_enabled)
        i2s_channel_disable(receiver_channel);
    if (transmitter_enabled)
        i2s_channel_disable(transmitter_channel);
    if (receiver_channel)
        i2s_del_channel(receiver_channel);
    if (transmitter_channel)
        i2s_del_channel(transmitter_channel);
    if (buzzer_stop_timer)
        esp_timer_delete(buzzer_stop_timer);
    nvs_close(bluetooth_memory);
}
