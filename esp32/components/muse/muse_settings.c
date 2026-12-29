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

#include "muse_settings.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#if CONFIG_MUSE_APP_VIEW
#include "esp_system.h"
#endif

#include "muse_link.h"

static const char *TAG = "muse_settings";

#define NS "muse"
#define DEFAULT_HOST "hatch.metaaivm.com"
#define TEXT_SIZE_KEY "text_sz5"     /* MUSE_TEXT_*; "text_size" had three */
#define TEXT_SIZE_UNSET 0xff

static struct {
    uint8_t volume;
    bool speaker_on;
    uint8_t startup_animation;
    uint8_t mic_gain;
    uint8_t brightness;
    uint16_t sleep_s;
    uint8_t text_size;
    bool wifi_on;
    bool ble_on;
    char ssid[MUSE_SSID_MAX + 1];
    char pass[MUSE_PASS_MAX + 1];
    char host[MUSE_HOST_MAX + 1];
    char vm[MUSE_VM_MAX + 1];
    char token[MUSE_TOKEN_MAX + 1];
} s = {
    .volume = CONFIG_MUSE_DEFAULT_VOLUME,
    .speaker_on = true,
    .startup_animation = 1,
    .mic_gain = 30,
    .brightness = 100,
    .sleep_s = 120,
    .text_size = TEXT_SIZE_UNSET,
    .wifi_on = true,
    .host = DEFAULT_HOST,
};

static SemaphoreHandle_t s_lock;
/* StopWatch samples this at the next press, never during an active call. */
static atomic_bool s_voice_notes;
#if CONFIG_MUSE_APP_VIEW
static bool s_apps_on;
#endif
static nvs_handle_t s_nvs;
#if CONFIG_MUSE_BOARD_ESP_MOSAICO
static char s_google_tts_key[256];
static char s_openai_key[512], s_claude_key[512], s_deepseek_key[512], s_glm_key[512], s_qwen_key[512], s_gemini_key[512];
static char s_qwen_workspace[64], s_qwen_model[64] = "qwen-plus";
static uint8_t s_qwen_region;
static char s_claude_model[64] = "claude-haiku-4-5";
static char s_openai_model[64] = "gpt-4.1-mini";
static uint8_t s_chat_provider, s_tts_provider;
static uint8_t s_news_count=3,s_news_region;
static uint8_t s_visual_background, s_visual_glasses, s_visual_scene;
#endif
static muse_setting_cb_t s_listener;
static int s_text_default = MUSE_TEXT_SMALL;

#define LOCKED(body) do { xSemaphoreTake(s_lock, portMAX_DELAY); body; xSemaphoreGive(s_lock); } while (0)

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Missing keys leave the default in place. */
static void load_str(const char *key, char *out, size_t len)
{
    size_t n = len;
    nvs_get_str(s_nvs, key, out, &n);
}

static void load_u8(const char *key, uint8_t *out)
{
    nvs_get_u8(s_nvs, key, out);
}

static void save_u8(const char *key, uint8_t v)
{
    nvs_set_u8(s_nvs, key, v);
    nvs_commit(s_nvs);
}

static void save_str(const char *key, const char *v)
{
    nvs_set_str(s_nvs, key, v);
    nvs_commit(s_nvs);
}

static void notify(muse_setting_t what)
{
    if (s_listener) {
        s_listener(what);
    }
}

/* The text size someone chose. Before there were five sizes, "text_size"
 * kept one of three for small screens' full-screen replies: their Small
 * (unscii-8), Medium (Montserrat 14) and Large (Montserrat 20) are now Extra
 * small, Small and Large. */
static void load_text_size(void)
{
    static const uint8_t FROM_THREE[] = { MUSE_TEXT_XSMALL, MUSE_TEXT_SMALL, MUSE_TEXT_LARGE };
    uint8_t v;
    if (nvs_get_u8(s_nvs, TEXT_SIZE_KEY, &v) == ESP_OK) {
        s.text_size = v < MUSE_TEXT_SIZES ? v : TEXT_SIZE_UNSET;
    } else if (nvs_get_u8(s_nvs, "text_size", &v) == ESP_OK && v < sizeof(FROM_THREE)) {
        s.text_size = FROM_THREE[v];
    }
}

esp_err_t muse_settings_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS layout changed, erasing");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        return err;
    }
    s_lock = xSemaphoreCreateMutex();
    err = nvs_open(NS, NVS_READWRITE, &s_nvs);
    if (err != ESP_OK) {
        return err;
    }

    uint8_t b;
    load_u8("volume", &s.volume);
    load_u8("startup_anim", &s.startup_animation);
    if (nvs_get_u8(s_nvs, "speaker", &b) == ESP_OK) {
        s.speaker_on = b;
    }
    load_u8("mic_gain", &s.mic_gain);
#if CONFIG_MUSE_BOARD_M5STACK_STOPWATCH_FAMILY && CONFIG_MUSE_REALTIME_VOICE
    if (nvs_get_u8(s_nvs, "voice_notes", &b) == ESP_OK) {
        atomic_store(&s_voice_notes, b != 0);
    }
#endif
    load_u8("bright", &s.brightness);
    nvs_get_u16(s_nvs, "sleep_s", &s.sleep_s);
    load_text_size();
#if CONFIG_MUSE_BOARD_ESP_MOSAICO
    load_str("google_tts_key", s_google_tts_key, sizeof(s_google_tts_key));
    load_str("gemini_key", s_gemini_key, sizeof(s_gemini_key));
    load_str("glm_key", s_glm_key, sizeof(s_glm_key));
    load_str("qwen_key", s_qwen_key, sizeof(s_qwen_key));
    load_str("qwen_workspace", s_qwen_workspace, sizeof(s_qwen_workspace));
    load_str("qwen_model", s_qwen_model, sizeof(s_qwen_model));
    load_u8("qwen_region", &s_qwen_region);
    if (s_qwen_region >= MUSE_QWEN_REGION_COUNT) s_qwen_region = 0;
    load_str("deepseek_key", s_deepseek_key, sizeof(s_deepseek_key));
    load_str("claude_key", s_claude_key, sizeof(s_claude_key));
    load_str("claude_model", s_claude_model, sizeof(s_claude_model));
    load_str("openai_key", s_openai_key, sizeof(s_openai_key));
    load_str("openai_model", s_openai_model, sizeof(s_openai_model));
    load_u8("chat_provider", &s_chat_provider);
    load_u8("tts_provider", &s_tts_provider);
    if (s_chat_provider >= MUSE_CHAT_COUNT) s_chat_provider = MUSE_CHAT_MUSE;
    if (s_tts_provider > MUSE_TTS_NONE) s_tts_provider = MUSE_TTS_GOOGLE;
    load_u8("news_count", &s_news_count);
    if(s_news_count<1 || s_news_count>3)s_news_count=3;
    load_u8("news_region", &s_news_region);s_news_region%=4;
    load_u8("visual_scene", &s_visual_scene);
    s_visual_scene %= MUSE_VISUAL_SCENE_COUNT;
    load_u8("visual_bg", &s_visual_background);
    load_u8("visual_glasses", &s_visual_glasses);
    s_visual_background %= MUSE_VISUAL_BACKGROUND_COUNT;
    if(s_visual_glasses==7)s_visual_glasses=1;
    else if(s_visual_glasses>=8)s_visual_glasses=0;
    s_visual_glasses %= MUSE_VISUAL_GLASSES_COUNT;
#endif
    if (nvs_get_u8(s_nvs, "wifi_on", &b) == ESP_OK) {
        s.wifi_on = b;
    }
    if (nvs_get_u8(s_nvs, "ble_on", &b) == ESP_OK) {
        s.ble_on = b;
    }
#if CONFIG_MUSE_APP_VIEW
    if (nvs_get_u8(s_nvs, "apps_on", &b) == ESP_OK) {
        s_apps_on = b;
    }
#endif
    load_str("ssid", s.ssid, sizeof(s.ssid));
    load_str("pass", s.pass, sizeof(s.pass));
    load_str("host", s.host, sizeof(s.host));
    load_str("vm", s.vm, sizeof(s.vm));
    load_str("token", s.token, sizeof(s.token));

    s.volume = clampi(s.volume, 0, 100);
    s.mic_gain = clampi(s.mic_gain, 0, MUSE_MIC_GAIN_MAX);
    s.brightness = clampi(s.brightness, 10, 100);
    ESP_LOGI(TAG, "vol %d%s, mic %d dB, bright %d, sleep %ds, wifi %s (%s), ble %s, muse %s",
             s.volume, s.speaker_on ? "" : " (speaker off)", s.mic_gain, s.brightness, s.sleep_s, s.wifi_on ? "on" : "off",
             "network saved by Link", s.ble_on ? "on" : "off", s.token[0] ? "token set" : "no token");
    return ESP_OK;
}

void muse_settings_set_listener(muse_setting_cb_t cb)
{
    s_listener = cb;
}

int muse_settings_volume(void) { return s.volume; }
bool muse_settings_startup_animation(void)
{
    bool on; LOCKED(on = s.startup_animation != 0); return on;
}
void muse_settings_set_startup_animation(bool on)
{
    LOCKED(s.startup_animation = on; save_u8("startup_anim", on));
}
bool muse_settings_speaker_on(void) { return s.speaker_on; }
int muse_settings_mic_gain(void) { return s.mic_gain; }
int muse_settings_brightness(void) { return s.brightness; }
int muse_settings_sleep_s(void) { return s.sleep_s; }
int muse_settings_text_size(void) { return s.text_size == TEXT_SIZE_UNSET ? s_text_default : s.text_size; }
bool muse_settings_wifi_on(void) { return s.wifi_on; }
bool muse_settings_ble_on(void) { return s.ble_on; }
bool muse_settings_voice_notes(void) { return atomic_load(&s_voice_notes); }

void muse_settings_set_voice_notes(bool on)
{
    atomic_store(&s_voice_notes, on);
    save_u8("voice_notes", on);
    notify(MUSE_SETTING_VOICE_NOTES);
}

#if CONFIG_MUSE_APP_VIEW
bool muse_settings_apps_on(void) { return s_apps_on; }

void muse_settings_set_apps_on(bool on)
{
    s_apps_on = on;
    save_u8("apps_on", on);
    esp_restart();   /* Muse learns of the app commands, or that there are none, as it reconnects */
}
#endif

/* Home Link owns the saved networks (this is the first); the local copy is only a fallback. */
void muse_settings_wifi(char ssid[MUSE_SSID_MAX + 1], char pass[MUSE_PASS_MAX + 1])
{
    if (muse_link_wifi_get(ssid, pass)) {
        return;
    }
    LOCKED({
        strlcpy(ssid, s.ssid, MUSE_SSID_MAX + 1);
        if (pass) {
            strlcpy(pass, s.pass, MUSE_PASS_MAX + 1);
        }
    });
}

void muse_settings_hatch_host(char out[MUSE_HOST_MAX + 1])
{
    LOCKED(strlcpy(out, s.host, MUSE_HOST_MAX + 1));
}

void muse_settings_hatch_vm(char out[MUSE_VM_MAX + 1])
{
    LOCKED(strlcpy(out, s.vm, MUSE_VM_MAX + 1));
}

void muse_settings_hatch_token(char out[MUSE_TOKEN_MAX + 1])
{
    LOCKED(strlcpy(out, s.token, MUSE_TOKEN_MAX + 1));
}

size_t muse_settings_hatch_token_len(void)
{
    size_t n;
    LOCKED(n = strlen(s.token));
    return n;
}

void muse_settings_set_volume(int pct)
{
    s.volume = clampi(pct, 0, 100);
    save_u8("volume", s.volume);
    notify(MUSE_SETTING_VOLUME);
}

void muse_settings_set_speaker_on(bool on)
{
    s.speaker_on = on;
    save_u8("speaker", on);
    notify(MUSE_SETTING_SPEAKER);
}

void muse_settings_set_mic_gain(int db)
{
    s.mic_gain = clampi(db, 0, MUSE_MIC_GAIN_MAX);
    save_u8("mic_gain", s.mic_gain);
    notify(MUSE_SETTING_MIC_GAIN);
}

void muse_settings_set_brightness(int pct)
{
    s.brightness = clampi(pct, 10, 100);
    save_u8("bright", s.brightness);
    notify(MUSE_SETTING_BRIGHTNESS);
}

void muse_settings_set_sleep_s(int secs)
{
    s.sleep_s = clampi(secs, 0, 3600);
    nvs_set_u16(s_nvs, "sleep_s", s.sleep_s);
    nvs_commit(s_nvs);
    notify(MUSE_SETTING_SLEEP);
}

void muse_settings_set_text_size(int size)
{
    s.text_size = clampi(size, MUSE_TEXT_XSMALL, MUSE_TEXT_XLARGE);
    save_u8(TEXT_SIZE_KEY, s.text_size);   /* the UI polls it */
}

void muse_settings_set_text_size_default(int size)
{
    s_text_default = clampi(size, MUSE_TEXT_XSMALL, MUSE_TEXT_XLARGE);
}

void muse_settings_set_wifi_on(bool on)
{
    s.wifi_on = on;
    save_u8("wifi_on", on);
    notify(MUSE_SETTING_WIFI);
}

void muse_settings_set_ble_on(bool on)
{
    s.ble_on = on;
    save_u8("ble_on", on);
    notify(MUSE_SETTING_BLE);
}

void muse_settings_set_wifi(const char *ssid, const char *pass)
{
    if (muse_link_wifi_set(ssid ? ssid : "", ssid && ssid[0] && pass ? pass : "")) {
        ESP_LOGI(TAG, "wifi network: %s", ssid && ssid[0] ? ssid : "(all forgotten)");
        notify(MUSE_SETTING_WIFI);
        return;
    }
    LOCKED({
        strlcpy(s.ssid, ssid ? ssid : "", sizeof(s.ssid));
        strlcpy(s.pass, s.ssid[0] && pass ? pass : "", sizeof(s.pass));
        save_str("ssid", s.ssid);
        save_str("pass", s.pass);
    });
    ESP_LOGI(TAG, "wifi network: %s", s.ssid[0] ? s.ssid : "(forgotten)");
    notify(MUSE_SETTING_WIFI);
}

void muse_settings_set_hatch_host(const char *host)
{
    LOCKED({
        strlcpy(s.host, host && host[0] ? host : DEFAULT_HOST, sizeof(s.host));
        save_str("host", s.host);
    });
    notify(MUSE_SETTING_HATCH);
}

void muse_settings_set_hatch_vm(const char *vm)
{
    LOCKED({
        strlcpy(s.vm, vm ? vm : "", sizeof(s.vm));
        save_str("vm", s.vm);
    });
    notify(MUSE_SETTING_HATCH);
}

esp_err_t muse_settings_set_hatch_token(const char *token, bool append)
{
    esp_err_t err = ESP_OK;
    LOCKED({
        size_t have = append ? strlen(s.token) : 0;
        size_t add = strlen(token ? token : "");
        if (have + add > MUSE_TOKEN_MAX) {
            err = ESP_ERR_INVALID_SIZE;
        } else {
            memcpy(s.token + have, token, add);
            s.token[have + add] = '\0';
            save_str("token", s.token);
        }
    });
    if (err == ESP_OK) {
        notify(MUSE_SETTING_HATCH);
    }
    return err;
}

#if CONFIG_MUSE_WAKEWORD_ENABLE
/* The wake word opt-in, kept apart (and last) so builds without the feature
 * compile this file exactly as before. Read from NVS on first use, which is
 * muse_wakeword_init() after muse_settings_init(). Default off: listening is
 * an explicit opt-in. */
static bool s_wakeword_on, s_wakeword_loaded;

bool muse_settings_wakeword_on(void)
{
    if (!s_wakeword_loaded) {
        uint8_t b = 0;
        esp_err_t err = nvs_get_u8(s_nvs, "ww_on", &b);
        s_wakeword_on = err == ESP_OK && b;
#if CONFIG_MUSE_BOARD_ESP_MOSAICO
        /* This Mosaico build enables Hey Muse on first use. A saved choice
         * still takes precedence after the user switches listening off. */
        if (err == ESP_ERR_NVS_NOT_FOUND) s_wakeword_on = true;
#endif
        s_wakeword_loaded = true;
    }
    return s_wakeword_on;
}

void muse_settings_set_wakeword_on(bool on)
{
    s_wakeword_on = on;
    s_wakeword_loaded = true;
    save_u8("ww_on", on);
    notify(MUSE_SETTING_WAKEWORD);
}
#endif

#if CONFIG_MUSE_PHOTO_NOTES
/* Photo with voice notes, kept apart like the wake word so builds without it
 * compile this file as before. Read from NVS on first use. Default off: the
 * camera takes photos only once the person turns it on. */
static atomic_bool s_photo_notes, s_photo_notes_loaded;

bool muse_settings_photo_notes(void)
{
    if (!atomic_load(&s_photo_notes_loaded)) {
        uint8_t b = 0;
        atomic_store(&s_photo_notes, nvs_get_u8(s_nvs, "photo_notes", &b) == ESP_OK && b);
        atomic_store(&s_photo_notes_loaded, true);
    }
    return atomic_load(&s_photo_notes);
}

void muse_settings_set_photo_notes(bool on)
{
    atomic_store(&s_photo_notes, on);
    atomic_store(&s_photo_notes_loaded, true);
    save_u8("photo_notes", on);
}
#endif

#if CONFIG_MUSE_BOARD_ESP_MOSAICO
int muse_settings_chat_provider(void)
{
    int value; LOCKED(value = s_chat_provider); return value;
}
void muse_settings_set_chat_provider(int provider)
{
    if (provider < MUSE_CHAT_MUSE || provider >= MUSE_CHAT_COUNT) return;
    LOCKED(s_chat_provider = provider; save_u8("chat_provider", provider));
}
int muse_settings_tts_provider(void)
{
    int value; LOCKED(value = s_tts_provider); return value;
}
void muse_settings_set_tts_provider(int provider)
{
    if (provider < MUSE_TTS_GOOGLE || provider > MUSE_TTS_NONE) return;
    LOCKED(s_tts_provider = provider; save_u8("tts_provider", provider));
}
bool muse_settings_openai_configured(void)
{
    bool configured; LOCKED(configured = s_openai_key[0] != 0); return configured;
}
void muse_settings_openai_key(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_openai_key));
}
void muse_settings_openai_model(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_openai_model));
}
bool muse_settings_set_openai_model(const char *model)
{
    if (!model || !model[0] || strlen(model) >= sizeof(s_openai_model)) return false;
    for (const char *p = model; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '-' || *p == '.' || *p == '_')) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "openai_model", model);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) snprintf(s_openai_model, sizeof(s_openai_model), "%s", model);
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_set_openai_key(const char *key)
{
    if (!s_lock || !key) return false;
    size_t n = strlen(key);
    if (!n || n >= sizeof(s_openai_key)) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)key[i] < 0x21 || (unsigned char)key[i] > 0x7e) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "openai_key", key);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) {
        memset(s_openai_key, 0, sizeof(s_openai_key));
        memcpy(s_openai_key, key, n);
    }
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_claude_configured(void)
{
    bool configured; LOCKED(configured = s_claude_key[0] != 0); return configured;
}
void muse_settings_claude_key(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_claude_key));
}
void muse_settings_claude_model(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_claude_model));
}
bool muse_settings_set_claude_model(const char *model)
{
    if (!s_lock || !model || !model[0] || strlen(model) >= sizeof(s_claude_model)) return false;
    for (const char *p = model; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '-' || *p == '.' || *p == '_')) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "claude_model", model);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) snprintf(s_claude_model, sizeof(s_claude_model), "%s", model);
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_set_claude_key(const char *key)
{
    if (!s_lock || !key) return false;
    size_t n = strlen(key);
    if (!n || n >= sizeof(s_claude_key)) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)key[i] < 0x21 || (unsigned char)key[i] > 0x7e) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "claude_key", key);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) {
        memset(s_claude_key, 0, sizeof(s_claude_key));
        memcpy(s_claude_key, key, n);
    }
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_deepseek_configured(void)
{
    bool configured; LOCKED(configured = s_deepseek_key[0] != 0); return configured;
}
void muse_settings_deepseek_key(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_deepseek_key));
}
bool muse_settings_set_deepseek_key(const char *key)
{
    if (!s_lock || !key) return false;
    size_t n = strlen(key);
    if (!n || n >= sizeof(s_deepseek_key)) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)key[i] < 0x21 || (unsigned char)key[i] > 0x7e) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "deepseek_key", key);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) {
        memset(s_deepseek_key, 0, sizeof(s_deepseek_key));
        memcpy(s_deepseek_key, key, n);
    }
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_glm_configured(void)
{
    bool configured; LOCKED(configured = s_glm_key[0] != 0); return configured;
}
void muse_settings_glm_key(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_glm_key));
}
bool muse_settings_set_glm_key(const char *key)
{
    if (!s_lock || !key) return false;
    size_t n = strlen(key);
    if (!n || n >= sizeof(s_glm_key)) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)key[i] < 0x21 || (unsigned char)key[i] > 0x7e) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "glm_key", key);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) {
        memset(s_glm_key, 0, sizeof(s_glm_key));
        memcpy(s_glm_key, key, n);
    }
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_gemini_configured(void)
{
    bool configured; LOCKED(configured = s_gemini_key[0] != 0); return configured;
}
void muse_settings_gemini_key(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_gemini_key));
}
bool muse_settings_set_gemini_key(const char *key)
{
    if (!s_lock || !key) return false;
    size_t n = strlen(key);
    if (!n || n >= sizeof(s_gemini_key)) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)key[i] < 0x21 || (unsigned char)key[i] > 0x7e) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "gemini_key", key);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) {
        memset(s_gemini_key, 0, sizeof(s_gemini_key));
        memcpy(s_gemini_key, key, n);
    }
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_qwen_configured(void)
{
    bool configured; LOCKED(configured = s_qwen_key[0] != 0); return configured;
}
void muse_settings_qwen_key(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_qwen_key));
}
bool muse_settings_set_qwen_key(const char *key)
{
    if (!s_lock || !key) return false;
    size_t n = strlen(key);
    if (!n || n >= sizeof(s_qwen_key)) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)key[i] < 0x21 || (unsigned char)key[i] > 0x7e) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "qwen_key", key);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) {
        memset(s_qwen_key, 0, sizeof(s_qwen_key));
        memcpy(s_qwen_key, key, n);
    }
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
void muse_settings_qwen_model(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_qwen_model));
}
bool muse_settings_set_qwen_model(const char *model)
{
    if (!s_lock || !model || !model[0] || strlen(model) >= sizeof(s_qwen_model)) return false;
    for (const char *p = model; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '-' || *p == '.' || *p == '_')) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "qwen_model", model);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) snprintf(s_qwen_model, sizeof(s_qwen_model), "%s", model);
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
bool muse_settings_qwen_ready(void)
{
    bool ready; LOCKED(ready = s_qwen_key[0] && s_qwen_workspace[0]); return ready;
}
int muse_settings_qwen_region(void)
{
    int region; LOCKED(region = s_qwen_region); return region;
}
void muse_settings_set_qwen_region(int region)
{
    if (region < 0 || region >= MUSE_QWEN_REGION_COUNT) return;
    LOCKED(s_qwen_region = region; save_u8("qwen_region", region));
}
void muse_settings_qwen_workspace(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_qwen_workspace));
}
bool muse_settings_set_qwen_workspace(const char *workspace)
{
    if (!s_lock || !workspace) return false;
    size_t n = strlen(workspace);
    if (!n || n >= sizeof(s_qwen_workspace) || workspace[0] == '-' || workspace[n - 1] == '-') return false;
    for (const char *p = workspace; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '-')) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "qwen_workspace", workspace);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) snprintf(s_qwen_workspace, sizeof(s_qwen_workspace), "%s", workspace);
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
int muse_settings_news_count(void){int v;LOCKED(v=s_news_count);return v;}
void muse_settings_set_news_count(int n){if(n<1||n>3)return;LOCKED(s_news_count=n;save_u8("news_count",n));}
int muse_settings_news_region(void){int v;LOCKED(v=s_news_region);return v;}
void muse_settings_set_news_region(int n){if(n<0||n>3)return;LOCKED(s_news_region=n;save_u8("news_region",n));}
int muse_settings_visual_scene(void) {int value;LOCKED(value=s_visual_scene);return value;}
void muse_settings_set_visual_scene(int index) {
    if(index<0 || index>=MUSE_VISUAL_SCENE_COUNT)return;
    LOCKED(s_visual_scene=index;save_u8("visual_scene",index));
}
int muse_settings_visual_background(void)
{
    int value; LOCKED(value = s_visual_background); return value;
}
int muse_settings_visual_glasses(void)
{
    int value; LOCKED(value = s_visual_glasses); return value;
}
void muse_settings_set_visual_background(int index)
{
    if (index < 0 || index >= MUSE_VISUAL_BACKGROUND_COUNT) return;
    LOCKED(s_visual_background = index; save_u8("visual_bg", index));
}
void muse_settings_set_visual_glasses(int index)
{
    if (index < 0 || index >= MUSE_VISUAL_GLASSES_COUNT) return;
    LOCKED(s_visual_glasses = index; save_u8("visual_glasses", index));
}
bool muse_settings_google_tts_configured(void)
{
    bool configured;
    LOCKED(configured = s_google_tts_key[0] != 0);
    return configured;
}

void muse_settings_google_tts_key(char *out, size_t size)
{
    LOCKED(snprintf(out, size, "%s", s_google_tts_key));
}

bool muse_settings_set_google_tts_key(const char *key)
{
    if (!s_lock || !key) return false;
    size_t length = strlen(key);
    if (!length || length >= sizeof(s_google_tts_key)) return false;
    for (size_t i = 0; i < length; i++) {
        if ((unsigned char)key[i] < 0x21 || (unsigned char)key[i] > 0x7e) return false;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_set_str(s_nvs, "google_tts_key", key);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err == ESP_OK) {
        memset(s_google_tts_key, 0, sizeof(s_google_tts_key));
        memcpy(s_google_tts_key, key, length);
    }
    xSemaphoreGive(s_lock);
    return err == ESP_OK;
}
#endif
