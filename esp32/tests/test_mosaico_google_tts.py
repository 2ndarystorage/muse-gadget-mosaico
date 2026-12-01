"""Exercise Google TTS buffering, partial I/O, failures and turn cancellation."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FAKES = r"""
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY -1
#define HTTP_METHOD_POST 1
#define MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL -42
#define ESP_LOGI(tag, ...) ((void)(tag))
typedef void *SemaphoreHandle_t;
typedef void *QueueHandle_t;
typedef void *esp_http_client_handle_t;
typedef struct {
    const char *url;
    void (*crt_bundle_attach)(void);
    int timeout_ms, buffer_size, buffer_size_tx;
} esp_http_client_config_t;
void esp_crt_bundle_attach(void);
void *heap_caps_malloc(size_t, int);
void *heap_caps_calloc(size_t, size_t, int);
SemaphoreHandle_t xSemaphoreCreateMutex(void);
int xSemaphoreTake(SemaphoreHandle_t,int);
int xSemaphoreGive(SemaphoreHandle_t);
void vSemaphoreDelete(SemaphoreHandle_t);
QueueHandle_t xQueueCreate(int, size_t);
int xQueueReceive(QueueHandle_t, void *, int);
int xQueueSend(QueueHandle_t, const void *, int);
void vQueueDelete(QueueHandle_t);
int xTaskCreatePinnedToCoreWithCaps(void (*)(void *), const char *, int, void *, int, void *, int, int);
void mbedtls_platform_zeroize(void *, size_t);
int mbedtls_base64_decode(unsigned char *, size_t, size_t *, const unsigned char *, size_t);
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *);
int esp_http_client_set_method(void *, int);
int esp_http_client_set_header(void *, const char *, const char *);
int esp_http_client_open(void *, int);
int esp_http_client_write(void *, const char *, int);
int64_t esp_http_client_fetch_headers(void *);
int esp_http_client_get_status_code(void *);
int esp_http_client_read(void *, char *, int);
bool esp_http_client_is_complete_data_received(void *);
int esp_http_client_close(void *);
int esp_http_client_cleanup(void *);
"""

HARNESS = r"""
#include "fakes.h"
#include "muse_google_tts.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>

void esp_crt_bundle_attach(void) {}
static void *queued;
static void (*worker)(void *);
static jmp_buf stop;
static bool configured = true, cancel_read;
static int provider;
static int status = 200;
static int64_t length_override;
static size_t offset, body_written;
static char request_body[2048];
static const char response[] = "{\"audioContent\":\"AQID\"}";
void *heap_caps_malloc(size_t n, int caps) {(void)caps; return malloc(n);}
void *heap_caps_calloc(size_t n, size_t size, int caps) {(void)caps; return calloc(n,size);}
SemaphoreHandle_t xSemaphoreCreateMutex(void) {return (void *)1;}
int xSemaphoreTake(void *p,int ticks) {(void)p;(void)ticks;return 1;}
int xSemaphoreGive(void *p) {(void)p;return 1;}
void vSemaphoreDelete(void *p) {(void)p;}
QueueHandle_t xQueueCreate(int n,size_t size) {(void)n;(void)size;return (void *)2;}
int xQueueReceive(void *q,void *dst,int ticks) {
    (void)q;
    if (!queued) {
        if (ticks == portMAX_DELAY) longjmp(stop, 1);
        return 0;
    }
    *(void **)dst=queued;queued=NULL;return 1;
}
int xQueueSend(void *q,const void *src,int ticks) {
    (void)q;(void)ticks;
    if (queued) return 0;
    queued=*(void *const *)src;return 1;
}
void vQueueDelete(void *q) {(void)q;}
int xTaskCreatePinnedToCoreWithCaps(void (*fn)(void *),const char *name,int stack,
                                  void *arg,int priority,void *handle,int core,int caps) {
    (void)name;(void)stack;(void)arg;(void)priority;(void)handle;(void)core;(void)caps;
    worker=fn;return 1;
}
void mbedtls_platform_zeroize(void *p,size_t n) {memset(p,0,n);}
bool muse_settings_google_tts_configured(void) {return configured;}
void muse_settings_google_tts_key(char *out,size_t n) {snprintf(out,n,"test-key");}
bool muse_settings_openai_configured(void) {return configured;}
void muse_settings_openai_key(char *out,size_t n) {snprintf(out,n,"test-openai-key");}
int muse_settings_tts_provider(void) {return provider;}
int mbedtls_base64_decode(unsigned char *dst,size_t cap,size_t *n,const unsigned char *src,size_t len) {
    assert(len==4 && !memcmp(src,"AQID",4));*n=3;
    if (cap<3) return MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL;
    dst[0]=1;dst[1]=2;dst[2]=3;return 0;
}
void *esp_http_client_init(const esp_http_client_config_t *cfg) {
    assert(!strcmp(cfg->url,provider==1 ? "https://api.openai.com/v1/audio/speech" : "https://texttospeech.googleapis.com/v1/text:synthesize"));
    assert(cfg->crt_bundle_attach);return (void *)3;
}
int esp_http_client_set_method(void *p,int method) {(void)p;assert(method==HTTP_METHOD_POST);return 0;}
int esp_http_client_set_header(void *p,const char *name,const char *value) {
    (void)p;
    if (!strcmp(name,"x-goog-api-key")) assert(!strcmp(value,"test-key"));
    if (!strcmp(name,"Authorization")) assert(!strcmp(value,"Bearer test-openai-key"));
    return 0;
}
int esp_http_client_open(void *p,int len) {
    (void)p;(void)len;offset=body_written=0;request_body[0]=0;return 0;
}
int esp_http_client_write(void *p,const char *data,int len) {
    (void)p;int n=len<7?len:7;
    memcpy(request_body+body_written,data,n);body_written+=n;request_body[body_written]=0;return n;
}
int64_t esp_http_client_fetch_headers(void *p) {(void)p;return length_override?length_override:sizeof(response)-1;}
int esp_http_client_get_status_code(void *p) {(void)p;return status;}
int esp_http_client_read(void *p,char *dst,int cap) {
    (void)p;
    if (cancel_read) {cancel_read=false;muse_google_tts_cancel();return 0;}
    size_t n=sizeof(response)-1-offset;
    if (n>(size_t)cap) n=cap;
    if (n>3) n=3;
    memcpy(dst,response+offset,n);offset+=n;return n;
}
bool esp_http_client_is_complete_data_received(void *p) {(void)p;return offset==sizeof(response)-1;}
int esp_http_client_close(void *p) {(void)p;return 0;}
int esp_http_client_cleanup(void *p) {(void)p;return 0;}
static void run_worker(void) {if (!setjmp(stop)) worker(NULL);}
static void read_failure(void) {
    uint8_t out[4];bool done,failed;
    assert(muse_google_tts_read(out,sizeof(out),&done,&failed)==0);
    assert(done && failed);
}
int main(void) {
    muse_google_tts_init();
    configured=false;
    assert(!muse_google_tts_start("hello"));
    configured=true;
    assert(muse_google_tts_start("hello"));
    run_worker();
    assert(strstr(request_body,"\"audioEncoding\":\"MP3\""));
    assert(strstr(request_body,"\"languageCode\":\"ja-JP\""));
    uint8_t out[4]={0};bool done,failed;
    assert(muse_google_tts_read(out,2,&done,&failed)==2 && !done && !failed);
    assert(out[0]==1 && out[1]==2);
    assert(muse_google_tts_read(out,2,&done,&failed)==1 && done && !failed && out[0]==3);
    status=403;
    assert(muse_google_tts_start("denied"));run_worker();read_failure();
    char message[64];muse_google_tts_status(message,sizeof(message));assert(strstr(message,"403"));
    status=200;length_override=3*1024*1024;
    assert(muse_google_tts_start("too large"));run_worker();read_failure();
    length_override=0;
    assert(muse_google_tts_start("old turn"));cancel_read=true;run_worker();
    assert(muse_google_tts_read(out,4,&done,&failed)==0 && !done);
    assert(muse_google_tts_start("next turn"));run_worker();
    assert(muse_google_tts_read(out,4,&done,&failed)==3 && done && !failed);
    assert(muse_google_tts_start("queued"));muse_google_tts_cancel();assert(!queued);
    provider=2;assert(!muse_google_tts_start("captions"));
    provider=1;assert(muse_google_tts_start("OpenAI voice"));run_worker();
    assert(strstr(request_body,"gpt-4o-mini-tts") && strstr(request_body,"\"response_format\":\"mp3\""));
    uint8_t raw[100];
    assert(muse_google_tts_read(raw,sizeof(raw),&done,&failed)==sizeof(response)-1 && done && !failed);
    assert(!memcmp(raw,response,sizeof(response)-1));
    puts("TTS partial I/O, API denial, size bounds and cancellation passed");
}
"""

class GoogleTtsTest(unittest.TestCase):
    def test_worker_handles_partial_io_failures_and_cancelled_turns(self):
        with tempfile.TemporaryDirectory() as directory:
            tmp = Path(directory)
            (tmp / "fakes.h").write_text(FAKES)
            headers = ["esp_err.h", "esp_crt_bundle.h", "esp_heap_caps.h",
                       "esp_http_client.h", "esp_log.h", "freertos/FreeRTOS.h",
                       "freertos/queue.h", "freertos/semphr.h", "freertos/task.h",
                       "mbedtls/base64.h", "mbedtls/platform_util.h"]
            for name in headers:
                target = tmp / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text('#include "fakes.h"\n')
            (tmp / "sdkconfig.h").write_text("#define CONFIG_MUSE_BOARD_ESP_MOSAICO 1\n")
            (tmp / "harness.c").write_text(HARNESS)
            cjson = ROOT / "managed_components/espressif__cjson/cJSON"
            command = ["cc", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-Wno-deprecated-declarations",
                       "-fsanitize=address,undefined", "-I", str(tmp),
                       "-I", str(ROOT / "components/muse"), "-I", str(cjson),
                       str(tmp / "harness.c"), str(ROOT / "components/muse/muse_google_tts.c"),
                       str(cjson / "cJSON.c"), "-lm", "-o", str(tmp / "tts")]
            built = subprocess.run(command, text=True, capture_output=True)
            self.assertEqual(built.returncode, 0, built.stderr)
            tested = subprocess.run([str(tmp / "tts")], text=True, capture_output=True)
            self.assertEqual(tested.returncode, 0, tested.stderr)

if __name__ == "__main__":
    unittest.main()
