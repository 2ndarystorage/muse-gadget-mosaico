/* XIAO ESP32S3 Sense PDM microphone and MAX98357A I2S amplifier. */
#include "voice_board.h"
#include "driver/gpio.h"
#include "driver/i2s_pdm.h"
#include "driver/i2s_std.h"
#include <math.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <limits.h>

static const char *TAG = "link.xiao_mic";
static i2s_chan_handle_t mic;
static i2s_chan_handle_t speaker;
static SemaphoreHandle_t speaker_lock;
static int speaker_volume = 60;
static bool enabled;
static bool settled;
static int32_t dc;

esp_err_t voice_board_init(void) {
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = 4;
    channel.dma_frame_num = 320;
    esp_err_t err = i2s_new_channel(&channel, NULL, &mic);
    if (err != ESP_OK) return err;
    const i2s_pdm_rx_config_t pdm = {
        .clk_cfg = I2S_PDM_RX_CLK_DEFAULT_CONFIG(VOICE_MIC_RATE),
        .slot_cfg = I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = { .clk = GPIO_NUM_42, .din = GPIO_NUM_41 },
    };
    err = i2s_channel_init_pdm_rx_mode(mic, &pdm);
    if (err != ESP_OK) { i2s_del_channel(mic); mic = NULL; return err; }
    gpio_set_drive_capability(GPIO_NUM_42, GPIO_DRIVE_CAP_0);
    ESP_LOGI(TAG, "PDM microphone ready at %d Hz", VOICE_MIC_RATE);
    i2s_chan_config_t tx = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    tx.auto_clear = true;
    const i2s_std_config_t output = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(VOICE_SPEAKER_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = GPIO_NUM_1, .ws = GPIO_NUM_2,
                      .dout = GPIO_NUM_4, .din = I2S_GPIO_UNUSED },
    };
    speaker_lock = xSemaphoreCreateMutex();
    if (!speaker_lock) return ESP_ERR_NO_MEM;
    err = i2s_new_channel(&tx, &speaker, NULL);
    if (err == ESP_OK) err = i2s_channel_init_std_mode(speaker, &output);
    if (err == ESP_OK) err = i2s_channel_enable(speaker);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "speaker init failed: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "MAX98357A I2S ready (BCLK=1 LRC=2 DIN=4)");
    return ESP_OK;
}

esp_err_t voice_board_mic_start(void) {
    if (!mic) return ESP_ERR_INVALID_STATE;
    if (enabled) return ESP_OK;
    esp_err_t err = i2s_channel_enable(mic);
    if (err == ESP_OK) { enabled = true; settled = false; }
    return err;
}
void voice_board_mic_stop(void) {
    if (enabled) { i2s_channel_disable(mic); enabled = false; }
}
/* Keep PDM/DC settling intact across wake detection and the start cue.
 * Drop queued cue/wake samples without waiting for future speech samples. */
size_t xiao_mic_discard_pending(void) {
    if (!mic || !enabled) return 0;
    int16_t discard[320];
    size_t dropped = 0;
    for (int i = 0; i < 16; ++i) {
        size_t bytes = 0;
        esp_err_t err = i2s_channel_read(mic, discard, sizeof(discard), &bytes, 0);
        dropped += bytes / sizeof(*discard);
        if (!bytes || err != ESP_OK) break;
    }
    return dropped;
}
size_t voice_board_mic_read(int16_t *pcm, size_t frames, int *peak) {
    *peak = 0;
    if (!enabled || !pcm) return 0;
    size_t bytes = 0;
    if (i2s_channel_read(mic, pcm, frames * sizeof(*pcm), &bytes, 1000) != ESP_OK) return 0;
    size_t count = bytes / sizeof(*pcm);
    if (!count) return 0;
    if (!settled) {
        int32_t sum = 0;
        for (size_t i = 0; i < count; ++i) sum += pcm[i];
        dc = sum / (int32_t)count * 256;
        settled = true;
    }
    for (size_t i = 0; i < count; ++i) {
        dc += ((int32_t)pcm[i] * 256 - dc) >> 8;
        int value = ((int)pcm[i] - (dc >> 8)) * 4;
        if (value > INT16_MAX) value = INT16_MAX;
        if (value < INT16_MIN) value = INT16_MIN;
        pcm[i] = (int16_t)value;
        int magnitude = value < 0 ? -value : value;
        if (magnitude > *peak) *peak = magnitude;
    }
    return count;
}
esp_err_t voice_board_speaker_write(const int32_t *frames, size_t count) {
    if (!speaker || !speaker_lock) return ESP_ERR_INVALID_STATE;
    if (xSemaphoreTake(speaker_lock, pdMS_TO_TICKS(2000)) != pdTRUE) return ESP_ERR_TIMEOUT;
    int32_t samples[256 * 2];
    esp_err_t err = ESP_OK;
    while (count) {
        size_t n = count < 256 ? count : 256;
        int volume = speaker_volume;
        for (size_t i = 0; i < n * 2; ++i)
            samples[i] = (int32_t)(((int64_t)frames[i] * volume) / 200);
        size_t written = 0, bytes = n * 2 * sizeof(*samples);
        err = i2s_channel_write(speaker, samples, bytes, &written, 2000);
        if (err != ESP_OK || written != bytes) {
            if (err == ESP_OK) err = ESP_ERR_TIMEOUT;
            break;
        }
        count -= n;
        frames += n * 2;
    }
    xSemaphoreGive(speaker_lock);
    return err;
}
void voice_board_amp(bool on) { (void)on; }
void voice_board_set_volume(int percent) {
    speaker_volume = percent < 0 ? 0 : percent > 100 ? 100 : percent;
}
bool voice_board_muted(void) { return false; }
bool voice_board_echo_cancelled(void) { return false; }
int voice_board_dial_steps(void) { return 0; }

/* Two quiet test tones, generated only on an explicit serial request. */
esp_err_t xiao_speaker_test(void) {
    if (!speaker) return ESP_ERR_INVALID_STATE;
    int32_t frames[240 * 2];
    for (int tone = 0; tone < 2; tone++) {
        float hz = tone ? 1000.0f : 700.0f;
        for (int block = 0; block < 60; block++) {
            for (int i = 0; i < 240; i++) {
                int pos = block * 240 + i;
                float fade = pos < 480 ? pos / 480.0f : pos > 13920 ? (14400-pos) / 480.0f : 1.0f;
                int32_t sample = (int32_t)(sinf(6.28318530718f * hz * pos / VOICE_SPEAKER_RATE) * fade * 0.08f * 2147483647.0f);
                frames[2*i] = sample;
                frames[2*i+1] = sample;
            }
            esp_err_t err = voice_board_speaker_write(frames, 240);
            if (err != ESP_OK) return err;
        }
        vTaskDelay(pdMS_TO_TICKS(150));
    }
    return ESP_OK;
}

/* Short recording cues. Queued start-cue mic samples are discarded; the
 * end cue plays with the mic stopped. The envelope prevents clicks. */
static esp_err_t recording_tone(float hz, int duration_ms) {
    if (!speaker) return ESP_ERR_INVALID_STATE;
    int32_t frames[240 * 2];
    const int total = VOICE_SPEAKER_RATE * duration_ms / 1000;
    for (int pos = 0; pos < total; pos += 240) {
        int count = total - pos < 240 ? total - pos : 240;
        for (int i = 0; i < count; ++i) {
            int t = pos + i;
            float fade = t < 480 ? t / 480.0f : t >= total - 480 ? (total - 1 - t) / 480.0f : 1.0f;
            int32_t sample = (int32_t)(sinf(6.28318530718f * hz * t / VOICE_SPEAKER_RATE) * fade * 0.20f * 2147483647.0f);
            frames[2*i] = frames[2*i+1] = sample;
        }
        esp_err_t err = voice_board_speaker_write(frames, count);
        if (err != ESP_OK) return err;
    }
    return ESP_OK;
}
esp_err_t xiao_wake_chime(void) { return recording_tone(1100.0f, 120); }
esp_err_t xiao_recording_end_chime(void) {
    esp_err_t err = recording_tone(880.0f, 70);
    if (err != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(60));
    err = recording_tone(660.0f, 70);
    vTaskDelay(pdMS_TO_TICKS(40));
    return err;
}
