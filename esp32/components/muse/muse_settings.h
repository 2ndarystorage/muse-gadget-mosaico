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

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "sdkconfig.h"

/*
 * User settings, persisted in NVS. Setters save immediately and then notify the
 * change listener (from the caller's task), which applies the setting to the
 * hardware. Brightness, auto-sleep and the speaker are polled where they're used,
 * as is the reply text size, which notifies nothing.
 */

#define MUSE_SSID_MAX 32
#define MUSE_PASS_MAX 64
#define MUSE_HOST_MAX 63
#define MUSE_VM_MAX 63
#define MUSE_TOKEN_MAX 1023

#define MUSE_MIC_GAIN_MAX 36      /* dB; ES7210 PGA, applied in 3 dB steps */

typedef enum {
    MUSE_SETTING_VOLUME,
    MUSE_SETTING_SPEAKER,
    MUSE_SETTING_MIC_GAIN,
    MUSE_SETTING_BRIGHTNESS,
    MUSE_SETTING_SLEEP,
    MUSE_SETTING_WIFI,          /* on/off or credentials */
    MUSE_SETTING_BLE,
    MUSE_SETTING_HATCH,
    MUSE_SETTING_VOICE_NOTES,
#if CONFIG_MUSE_WAKEWORD_ENABLE
    MUSE_SETTING_WAKEWORD,      /* the wake word opt-in changed */
#endif
} muse_setting_t;

typedef void (*muse_setting_cb_t)(muse_setting_t what);

esp_err_t muse_settings_init(void);
void muse_settings_set_listener(muse_setting_cb_t cb);

int muse_settings_volume(void);         /* 0..100 */
bool muse_settings_startup_animation(void);
void muse_settings_set_startup_animation(bool on);
bool muse_settings_speaker_on(void);    /* off: replies are shown, not played */
int muse_settings_mic_gain(void);       /* dB, 0..MUSE_MIC_GAIN_MAX */
int muse_settings_brightness(void);     /* 10..100 */
int muse_settings_sleep_s(void);        /* 0 = never */
/* The size of reply text on screen, from Extra small to Extra large. Until
 * it's chosen, the screen's own default (muse_settings_set_text_size_default). */
enum { MUSE_TEXT_XSMALL, MUSE_TEXT_SMALL, MUSE_TEXT_MEDIUM, MUSE_TEXT_LARGE, MUSE_TEXT_XLARGE, MUSE_TEXT_SIZES };
int muse_settings_text_size(void);
/* The UI's size for a person who hasn't chosen one: what the screen showed
 * before the setting existed. Not saved. */
void muse_settings_set_text_size_default(int size);
bool muse_settings_wifi_on(void);
bool muse_settings_ble_on(void);
/* StopWatch: false selects realtime PTT; true selects voice notes only. */
bool muse_settings_voice_notes(void);
void muse_settings_set_voice_notes(bool on);
#if CONFIG_MUSE_WAKEWORD_ENABLE
bool muse_settings_wakeword_on(void);   /* hands-free listening opt-in; default off */
#endif
/* With CONFIG_MUSE_APP_VIEW, Apps in Settings (off until the person turns
 * them on): whether the gadget runs the apps their Muse makes. Changing it
 * restarts the gadget, so Muse learns of the app commands as it reconnects. */
bool muse_settings_apps_on(void);
void muse_settings_set_apps_on(bool on);
#if CONFIG_MUSE_PHOTO_NOTES
/* Photo with voice notes (muse_photo_note.h); default off. */
bool muse_settings_photo_notes(void);
void muse_settings_set_photo_notes(bool on);
#endif

void muse_settings_wifi(char ssid[MUSE_SSID_MAX + 1], char pass[MUSE_PASS_MAX + 1]);
void muse_settings_hatch_host(char out[MUSE_HOST_MAX + 1]);
void muse_settings_hatch_vm(char out[MUSE_VM_MAX + 1]);
void muse_settings_hatch_token(char out[MUSE_TOKEN_MAX + 1]);
size_t muse_settings_hatch_token_len(void);

void muse_settings_set_volume(int pct);
void muse_settings_set_speaker_on(bool on);
void muse_settings_set_mic_gain(int db);
void muse_settings_set_brightness(int pct);
void muse_settings_set_sleep_s(int secs);
void muse_settings_set_text_size(int size);
void muse_settings_set_wifi_on(bool on);
void muse_settings_set_ble_on(bool on);
#if CONFIG_MUSE_WAKEWORD_ENABLE
void muse_settings_set_wakeword_on(bool on);
#endif
/* A network name is remembered first among the saved ones and joined now;
 * an empty ssid forgets every saved network. */
void muse_settings_set_wifi(const char *ssid, const char *pass);
void muse_settings_set_hatch_host(const char *host);
void muse_settings_set_hatch_vm(const char *vm);
/* append=true adds to the stored token (for chunked BLE writes). */
esp_err_t muse_settings_set_hatch_token(const char *token, bool append);

#if CONFIG_MUSE_BOARD_ESP_MOSAICO
bool muse_settings_google_tts_configured(void);
void muse_settings_google_tts_key(char *out, size_t size);
bool muse_settings_set_google_tts_key(const char *key);
enum { MUSE_CHAT_MUSE, MUSE_CHAT_OPENAI, MUSE_CHAT_CLAUDE, MUSE_CHAT_DEEPSEEK, MUSE_CHAT_GLM, MUSE_CHAT_QWEN, MUSE_CHAT_GEMINI, MUSE_CHAT_COUNT };
enum { MUSE_TTS_GOOGLE, MUSE_TTS_OPENAI, MUSE_TTS_NONE };
int muse_settings_chat_provider(void);
void muse_settings_set_chat_provider(int provider);
int muse_settings_tts_provider(void);
void muse_settings_set_tts_provider(int provider);
bool muse_settings_openai_configured(void);
void muse_settings_openai_key(char *out, size_t size);
bool muse_settings_set_openai_key(const char *key);
void muse_settings_openai_model(char *out, size_t size);
bool muse_settings_set_openai_model(const char *model);
bool muse_settings_deepseek_configured(void);
bool muse_settings_gemini_configured(void);
void muse_settings_gemini_key(char *out, size_t size);
bool muse_settings_set_gemini_key(const char *key);
bool muse_settings_glm_configured(void);
void muse_settings_glm_key(char *out, size_t size);
bool muse_settings_set_glm_key(const char *key);
bool muse_settings_qwen_configured(void);
bool muse_settings_qwen_ready(void);
void muse_settings_qwen_key(char *out, size_t size);
bool muse_settings_set_qwen_key(const char *key);
int muse_settings_qwen_region(void);
void muse_settings_set_qwen_region(int region);
enum { MUSE_QWEN_REGION_COUNT = 5 };
void muse_settings_qwen_workspace(char *out, size_t size);
bool muse_settings_set_qwen_workspace(const char *workspace);
void muse_settings_qwen_model(char *out, size_t size);
bool muse_settings_set_qwen_model(const char *model);
void muse_settings_deepseek_key(char *out, size_t size);
bool muse_settings_set_deepseek_key(const char *key);
bool muse_settings_claude_configured(void);
void muse_settings_claude_key(char *out, size_t size);
bool muse_settings_set_claude_key(const char *key);
void muse_settings_claude_model(char *out, size_t size);
bool muse_settings_set_claude_model(const char *model);
enum { MUSE_VISUAL_BACKGROUND_COUNT = 9, MUSE_VISUAL_GLASSES_COUNT = 7, MUSE_VISUAL_SCENE_COUNT = 5 };
int muse_settings_news_count(void);
void muse_settings_set_news_count(int count);
int muse_settings_news_region(void);
void muse_settings_set_news_region(int region);
int muse_settings_visual_scene(void);
void muse_settings_set_visual_scene(int index);
int muse_settings_visual_background(void);
int muse_settings_visual_glasses(void);
void muse_settings_set_visual_background(int index);
void muse_settings_set_visual_glasses(int index);
#endif
