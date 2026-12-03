/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "sdkconfig.h"
#include "muse_usb_setup.h"
#if CONFIG_ESP_IRIS_MAX_RPC_HANDLERS < 11
#error "Muse setup needs eight application RPCs plus three recovery RPCs"
#endif
#include "esp_err.h"
#include "esp_iris.h"
#include "iris_ota_support.h"
#include <stdio.h>
#include <string.h>
#include "mbedtls/platform_util.h"
#include "muse_audio.h"
#include "muse_google_tts.h"
#include "muse_openai_chat.h"
#include "muse_chat.h"
#include "muse_link.h"
#include "muse_settings.h"
#include "muse_voice.h"
#include "muse_wakeword_glue.h"
#include "driver/gpio.h"

static esp_err_t audio_status(const esp_iris_rpc_request_t *request, uint8_t *response,
                              size_t capacity, size_t *size, void *ctx)
{
    (void)request;
    (void)ctx;
    gpio_input_enable(GPIO_NUM_45);
    muse_wakeword_status_t wake;
    muse_wakeword_status(&wake);
    int n = snprintf((char *)response, capacity,
        "{\"speaker\":%d,\"volume\":%d,\"pa\":%d,\"dac31\":%d,\"dac32\":%d,"
        "\"power12\":%d,\"wake_enabled\":%d,\"listening\":%d,\"state\":%d,"
        "\"wakes\":%lu,\"submits\":%lu,\"drops\":%lu}",
        muse_settings_speaker_on(), muse_settings_volume(), gpio_get_level(GPIO_NUM_45),
        muse_audio_codec_register(0x31), muse_audio_codec_register(0x32),
        muse_audio_codec_register(0x12), wake.enabled, wake.listening, wake.state,
        (unsigned long)wake.wakes, (unsigned long)wake.submits, (unsigned long)wake.dropped_frames);
    if (n < 0 || (size_t)n >= capacity) return ESP_ERR_NO_MEM;
    muse_audio_output_status_t output;
    muse_audio_output_status(&output);
    n--;
    int added = snprintf((char *)response + n, capacity - n,
        ",\"frames\":%lu,\"errors\":%lu,\"peak\":%d,\"muted\":%d,\"registers\":[",
        (unsigned long)output.frames, (unsigned long)output.errors, output.peak, output.muted);
    if (added < 0 || (size_t)added >= capacity - n) return ESP_ERR_NO_MEM;
    n += added;
    for (int reg = 0; reg <= 0x45; reg++) {
        added = snprintf((char *)response + n, capacity - n, "%s%d",
                         reg ? "," : "", muse_audio_codec_register(reg));
        if (added < 0 || (size_t)added >= capacity - n) return ESP_ERR_NO_MEM;
        n += added;
    }
    char tts_status[64];
    muse_google_tts_status(tts_status, sizeof(tts_status));
    added = snprintf((char *)response + n, capacity - n,
        "],\"tts_configured\":%d,\"tts_status\":\"%s\",\"openai_configured\":%d,"
        "\"chat_provider\":%d,\"tts_provider\":%d,\"muse_configured\":%d,\"pins\":[",
        muse_settings_google_tts_configured(), tts_status, muse_settings_openai_configured(),
        muse_settings_chat_provider(), muse_settings_tts_provider(), muse_link_sdk_token() != NULL);
    if (added < 0 || (size_t)added >= capacity - n) return ESP_ERR_NO_MEM;
    n += added;
    const int pins[] = {37, 40, 45, 49, 52, 54};
    for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); i++) {
        gpio_io_config_t io = {0};
        if (gpio_get_io_config(pins[i], &io) != ESP_OK) return ESP_FAIL;
        added = snprintf((char *)response + n, capacity - n,
            "%s{\"gpio\":%d,\"out\":%u,\"signal\":%u,\"sleep\":%u}",
            i ? "," : "", pins[i], io.oe, io.sig_out, io.slp_sel);
        if (added < 0 || (size_t)added >= capacity - n) return ESP_ERR_NO_MEM;
        n += added;
    }
    if (capacity - n < 3) return ESP_ERR_NO_MEM;
    response[n++] = ']';
    response[n++] = '}';
    *size = n;
    return ESP_OK;
}

static esp_err_t audio_test(const esp_iris_rpc_request_t *request, uint8_t *response,
                            size_t capacity, size_t *size, void *ctx)
{
    (void)request;
    (void)response;
    (void)capacity;
    (void)ctx;
    *size = 0;
    gpio_dump_io_configuration(stdout, (1ULL << 37) | (1ULL << 40) |
        (1ULL << 45) | (1ULL << 49) | (1ULL << 52) | (1ULL << 54));
    muse_voice_request_mp3test();
    return ESP_OK;
}


/* USB operations for deterministic news playback and its TTS selection. */
static esp_err_t news_control(const esp_iris_rpc_request_t *request,uint8_t *response,
                              size_t capacity,size_t *size,void *ctx)
{
    *size=0;
    static const char ack[]={"{\"accepted\":true}"};
    if(capacity<sizeof(ack)-1)return ESP_ERR_NO_MEM;
    if(ctx) {
        if(!request->payload || request->payload_size!=1 || request->payload[0]>MUSE_TTS_NONE)return ESP_ERR_INVALID_ARG;
        muse_settings_set_tts_provider(request->payload[0]);
    } else {
        if(request->payload_size)return ESP_ERR_INVALID_ARG;
        if(!muse_voice_news())return ESP_ERR_INVALID_STATE;
    }
    memcpy(response,ack,sizeof(ack)-1);*size=sizeof(ack)-1;return ESP_OK;
}

/* Raw UTF-8/ASCII key in, acknowledgement only out. Never echo credentials. */
static esp_err_t google_tts_key_set(const esp_iris_rpc_request_t *request, uint8_t *response,
                                   size_t capacity, size_t *size, void *ctx)
{
    *size = 0;
    bool muse = ctx == (void *)2;
    bool openai = ctx == (void *)1;
    if (!request->payload || !request->payload_size || request->payload_size > (muse ? 48 : openai ? 511 : 255))
        return ESP_ERR_INVALID_ARG;
    for (size_t i = 0; i < request->payload_size; i++) {
        if (request->payload[i] < 0x21 || request->payload[i] > 0x7e)
            return ESP_ERR_INVALID_ARG;
    }
    static const char ack[] = "{\"saved\":true}";
    if (capacity < sizeof(ack) - 1) return ESP_ERR_NO_MEM;
    char key[512];
    memcpy(key, request->payload, request->payload_size);
    key[request->payload_size] = 0;
    bool saved = muse ? muse_link_sdk_token_set(key) : openai ? muse_settings_set_openai_key(key) : muse_settings_set_google_tts_key(key);
    mbedtls_platform_zeroize(key, sizeof(key));
    if (!saved) return ESP_FAIL;
    if (openai) { muse_hatch_turn_cancel(); muse_openai_chat_clear(); }
    memcpy(response, ack, sizeof(ack) - 1);
    *size = sizeof(ack) - 1;
    return ESP_OK;
}

void muse_mirror_iris_register(void);

/*
 * ESP-Iris on the ESP-Mosaico's USB-C port, as Espressif's application
 * template starts it: the board's Vibe Mode firmware switches a running app
 * back to Vibe Mode over it to install the next build, a crash loop falls back
 * to Vibe Mode, and it marks a newly installed app healthy a few seconds in.
 * The mirror's RPCs register before Iris starts, as its other services do.
 */
void muse_mosaico_iris_start(void)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_boot_probe());
#if CONFIG_MUSE_MIRROR_IRIS
    muse_mirror_iris_register();
#endif
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_rpc_register(0x4d41, 1, audio_status, NULL));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_rpc_register(0x4d41, 2, audio_test, NULL));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_rpc_register(0x4d41, 3, google_tts_key_set, NULL));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_rpc_register(0x4d41, 4, google_tts_key_set, (void *)1));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_rpc_register(0x4d41, 5, google_tts_key_set, (void *)2));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_rpc_register(0x4d41, 6, news_control, NULL));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_rpc_register(0x4d41, 7, news_control, (void *)1));
    ESP_ERROR_CHECK(esp_iris_rpc_register(0x4d41, 8, muse_usb_setup_rpc, NULL));
    iris_ota_support_start();
}
