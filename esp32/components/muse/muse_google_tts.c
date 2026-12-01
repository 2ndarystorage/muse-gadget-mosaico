#include "muse_google_tts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mbedtls/base64.h"
#include "mbedtls/platform_util.h"
#include "muse_settings.h"

#define RESPONSE_LIMIT (2 * 1024 * 1024)
#define TEXT_LIMIT 5000

typedef struct {
    uint32_t generation;
    char key[512];
    int provider;
    char *text;
} tts_job_t;

static const char *TAG = "muse_google_tts";
static SemaphoreHandle_t s_lock;
static QueueHandle_t s_jobs;
static uint32_t s_generation;
static uint8_t *s_audio;
static size_t s_size, s_position;
static bool s_finished, s_failed;
static char s_status[64] = "Ready";

static void free_job(tts_job_t *job)
{
    mbedtls_platform_zeroize(job->key, sizeof(job->key));
    free(job->text);
    free(job);
}

static bool current_job(const tts_job_t *job)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool current = job->generation == s_generation;
    xSemaphoreGive(s_lock);
    return current;
}

static uint8_t *synthesize(const tts_job_t *job, size_t *audio_size, char *error, size_t error_size)
{
    uint8_t *audio = NULL;
    char *response = NULL;
    cJSON *reply = NULL;
    cJSON *request = cJSON_CreateObject();
    if (!request) {
        snprintf(error, error_size, "Out of memory");
        return NULL;
    }
    bool complete;
    if (job->provider == MUSE_TTS_OPENAI) {
        complete = cJSON_AddStringToObject(request, "model", "gpt-4o-mini-tts") &&
            cJSON_AddStringToObject(request, "voice", "coral") &&
            cJSON_AddStringToObject(request, "input", job->text) &&
            cJSON_AddStringToObject(request, "instructions", "Speak naturally and clearly in Japanese.") &&
            cJSON_AddStringToObject(request, "response_format", "mp3");
    } else {
        cJSON *input = cJSON_AddObjectToObject(request, "input");
        cJSON *voice = cJSON_AddObjectToObject(request, "voice");
        cJSON *config = cJSON_AddObjectToObject(request, "audioConfig");
        complete = input && voice && config &&
        cJSON_AddStringToObject(input, "text", job->text) &&
        cJSON_AddStringToObject(voice, "languageCode", "ja-JP") &&
        cJSON_AddStringToObject(voice, "name", "ja-JP-Standard-A") &&
        cJSON_AddStringToObject(config, "audioEncoding", "MP3");
    }
    char *body = complete ? cJSON_PrintUnformatted(request) : NULL;
    cJSON_Delete(request);
    if (!body) {
        snprintf(error, error_size, "Out of memory");
        return NULL;
    }
    esp_http_client_config_t cfg = {
        .url = job->provider == MUSE_TTS_OPENAI ? "https://api.openai.com/v1/audio/speech"
                                               : "https://texttospeech.googleapis.com/v1/text:synthesize",
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 20000,
        .buffer_size = 4096,
        .buffer_size_tx = 1024,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        free(body);
        snprintf(error, error_size, "HTTP allocation failed");
        return NULL;
    }
    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    if (job->provider == MUSE_TTS_OPENAI) {
        char auth[520];
        snprintf(auth, sizeof(auth), "Bearer %s", job->key);
        esp_http_client_set_header(client, "Authorization", auth);
        mbedtls_platform_zeroize(auth, sizeof(auth));
    } else esp_http_client_set_header(client, "x-goog-api-key", job->key);
    size_t body_size = strlen(body);
    esp_err_t err = esp_http_client_open(client, body_size);
    size_t sent = 0;
    while (err == ESP_OK && sent < body_size && current_job(job)) {
        int n = esp_http_client_write(client, body + sent, body_size - sent);
        if (n <= 0) {
            err = ESP_FAIL;
            break;
        }
        sent += n;
    }
    free(body);
    if (err != ESP_OK || sent != body_size || !current_job(job)) {
        snprintf(error, error_size, "TTS connection failed");
        goto cleanup;
    }
    int64_t length = esp_http_client_fetch_headers(client);
    int status = esp_http_client_get_status_code(client);
    if (status != 200) {
        snprintf(error, error_size, "%s TTS HTTP %d", job->provider == MUSE_TTS_OPENAI ? "OpenAI" : "Google", status);
        goto cleanup;
    }
    if (length > RESPONSE_LIMIT) {
        snprintf(error, error_size, "TTS response too large");
        goto cleanup;
    }
    size_t capacity = length > 0 ? (size_t)length + 1 : RESPONSE_LIMIT + 1;
    response = heap_caps_malloc(capacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!response) {
        snprintf(error, error_size, "TTS response allocation failed");
        goto cleanup;
    }
    size_t used = 0;
    while (used < capacity - 1 && current_job(job)) {
        int n = esp_http_client_read(client, response + used, capacity - 1 - used);
        if (n <= 0) break;
        used += n;
    }
    if (!current_job(job)) {
        snprintf(error, error_size, "Cancelled");
        goto cleanup;
    }
    if (!esp_http_client_is_complete_data_received(client)) {
        snprintf(error, error_size, "Incomplete TTS response");
        goto cleanup;
    }
    response[used] = 0;
    if (job->provider == MUSE_TTS_OPENAI) {
        if (!used) { snprintf(error, error_size, "TTS audio missing"); goto cleanup; }
        audio = (uint8_t *)response;
        response = NULL;
        *audio_size = used;
        goto cleanup;
    }
    reply = cJSON_Parse(response);
    const cJSON *field = cJSON_GetObjectItemCaseSensitive(reply, "audioContent");
    if (!cJSON_IsString(field) || !field->valuestring[0]) {
        snprintf(error, error_size, "TTS audio missing");
        goto cleanup;
    }
    const unsigned char *encoded = (const unsigned char *)field->valuestring;
    size_t encoded_size = strlen(field->valuestring);
    size_t decoded_size = 0;
    int result = mbedtls_base64_decode(NULL, 0, &decoded_size, encoded, encoded_size);
    if (result != MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL || !decoded_size || decoded_size > RESPONSE_LIMIT) {
        snprintf(error, error_size, "Invalid TTS audio");
        goto cleanup;
    }
    audio = heap_caps_malloc(decoded_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!audio || mbedtls_base64_decode(audio, decoded_size, audio_size, encoded, encoded_size)) {
        free(audio);
        audio = NULL;
        snprintf(error, error_size, "TTS audio decode failed");
    }

cleanup:
    cJSON_Delete(reply);
    free(response);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return audio;
}

static void tts_task(void *arg)
{
    (void)arg;
    tts_job_t *job;
    for (;;) {
        if (xQueueReceive(s_jobs, &job, portMAX_DELAY) != pdTRUE) continue;
        size_t size = 0;
        char error[64] = "";
        uint8_t *audio = current_job(job) ? synthesize(job, &size, error, sizeof(error)) : NULL;
        xSemaphoreTake(s_lock, portMAX_DELAY);
        if (job->generation == s_generation) {
            s_audio = audio;
            s_size = audio ? size : 0;
            s_position = 0;
            s_finished = true;
            s_failed = audio == NULL;
            snprintf(s_status, sizeof(s_status), "%s", audio ? "Speech ready" : error);
            ESP_LOGI(TAG, "synthesis %s, %u bytes", audio ? "ready" : "failed", (unsigned)s_size);
            audio = NULL;
        }
        xSemaphoreGive(s_lock);
        free(audio);
        free_job(job);
    }
}

void muse_google_tts_init(void)
{
    if (s_lock) return;
    s_lock = xSemaphoreCreateMutex();
    s_jobs = xQueueCreate(1, sizeof(tts_job_t *));
    if (!s_lock || !s_jobs || xTaskCreatePinnedToCoreWithCaps(
            tts_task, "google_tts", 12288, NULL, 4, NULL, 0,
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        if (s_jobs) vQueueDelete(s_jobs);
        if (s_lock) vSemaphoreDelete(s_lock);
        s_jobs = NULL;
        s_lock = NULL;
        snprintf(s_status, sizeof(s_status), "TTS task allocation failed");
    }
}

void muse_google_tts_cancel(void)
{
    if (!s_lock) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_generation++;
    free(s_audio);
    s_audio = NULL;
    s_size = s_position = 0;
    s_finished = s_failed = false;
    xSemaphoreGive(s_lock);
    tts_job_t *queued;
    if (xQueueReceive(s_jobs, &queued, 0) == pdTRUE) free_job(queued);
}

bool muse_google_tts_start(const char *text)
{
    int provider = muse_settings_tts_provider();
    if (!s_lock || !text || !text[0] || strlen(text) > TEXT_LIMIT || provider == MUSE_TTS_NONE ||
        !(provider == MUSE_TTS_OPENAI ? muse_settings_openai_configured() : muse_settings_google_tts_configured())) return false;
    muse_google_tts_cancel();
    tts_job_t *job = calloc(1, sizeof(*job));
    if (!job) return false;
    job->text = heap_caps_malloc(strlen(text) + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!job->text) {
        free(job);
        return false;
    }
    strcpy(job->text, text);
    job->provider = provider;
    if (provider == MUSE_TTS_OPENAI) muse_settings_openai_key(job->key, sizeof(job->key));
    else muse_settings_google_tts_key(job->key, sizeof(job->key));
    xSemaphoreTake(s_lock, portMAX_DELAY);
    job->generation = s_generation;
    snprintf(s_status, sizeof(s_status), "Synthesizing...");
    xSemaphoreGive(s_lock);
    if (xQueueSend(s_jobs, &job, 0) != pdTRUE) {
        free_job(job);
        return false;
    }
    return true;
}

size_t muse_google_tts_read(uint8_t *dst, size_t capacity, bool *done, bool *failed)
{
    *done = *failed = false;
    if (!s_lock) return 0;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    size_t n = s_size - s_position;
    if (n > capacity) n = capacity;
    if (n) memcpy(dst, s_audio + s_position, n);
    s_position += n;
    *done = s_finished && s_position == s_size;
    *failed = *done && s_failed;
    if (*done) {
        free(s_audio);
        s_audio = NULL;
        s_size = s_position = 0;
    }
    xSemaphoreGive(s_lock);
    return n;
}

void muse_google_tts_status(char *dst, size_t capacity)
{
    int provider = muse_settings_tts_provider();
    if (provider == MUSE_TTS_NONE) { snprintf(dst, capacity, "Captions only"); return; }
    if (!(provider == MUSE_TTS_OPENAI ? muse_settings_openai_configured() : muse_settings_google_tts_configured())) {
        snprintf(dst, capacity, "API key not set");
        return;
    }
    if (s_lock) xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(dst, capacity, "%s", s_status);
    if (s_lock) xSemaphoreGive(s_lock);
}
