/* Authenticated, local-network companion API. No Muse/Google credentials
 * are exposed; device-control tokens are separate from cloud credentials. */
#include "xiao_reader_api.h"
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include "cJSON.h"
#include "config_store.h"
#include "esp_http_server.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/idf_additions.h"
#include "esp_timer.h"
#include "esp_app_desc.h"
#include "muse_chat.h"
#include "mbedtls/base64.h"
#include "xiao_sense_camera.h"
#include "wifi_mgr.h"
#include "xiao_tts.h"
#if CONFIG_HOMEHUB_EPAPER_I2C_CHAT
#include "epaper_chat.h"
#endif

extern void xiao_wake_set_enabled(bool enabled);
extern bool xiao_wake_is_enabled(void);
#include "voice_player.h"
static const char *TAG="link.reader";
static char token[65];
static SemaphoreHandle_t lock;
static atomic_bool busy, photographing;
static unsigned photo_job;
static unsigned char *photo_data;
static size_t photo_len;
static const char *photo_error;
static SemaphoreHandle_t photo_lock;
static unsigned seq;
static struct { unsigned id; char role[12]; char text[4096]; } *messages;
static unsigned count;
bool xiao_reader_is_busy(void) { return atomic_load(&busy) || atomic_load(&photographing) || xiao_tts_pending(); }
bool xiao_reader_try_busy(void) {
    if(atomic_load(&photographing) || xiao_tts_pending() || voice_player_active())return false;
    return !atomic_exchange(&busy,true);
}
bool xiao_reader_token_matches(const uint8_t *candidate,size_t len) {
    if(!candidate || len!=64 || strlen(token)!=64)return false;
    unsigned diff=0;for(size_t i=0;i<64;i++)diff|=candidate[i]^(uint8_t)token[i];
    return diff==0;
}
void xiao_reader_busy(bool value) { atomic_store(&busy,value); }
void xiao_reader_event(const char *role,const char *text) {
    if (!lock || !messages || !text || !*text) return;
    xSemaphoreTake(lock,portMAX_DELAY);
    if (count==16) { memmove(messages,messages+1,15*sizeof(*messages));count--; }
    messages[count].id=++seq;
    strlcpy(messages[count].role,role,sizeof(messages[count].role));
    strlcpy(messages[count].text,text,sizeof(messages[count].text));count++;
    xSemaphoreGive(lock);
}
static bool auth(httpd_req_t *req) {
    char key[65]={0};
    if (httpd_req_get_hdr_value_str(req,"X-Device-Token",key,sizeof(key))!=ESP_OK) {
        httpd_resp_send_err(req,HTTPD_401_UNAUTHORIZED,"device token required");return false;
    }
    unsigned diff=0;
    for (size_t i=0;i<64;i++) diff|=(unsigned char)key[i]^(unsigned char)token[i];
    if (strlen(key)!=64 || diff) { httpd_resp_send_err(req,HTTPD_401_UNAUTHORIZED,"invalid device token");return false; }
    return true;
}
static esp_err_t json_reply(httpd_req_t *req,cJSON *root) {
    char *s=cJSON_PrintUnformatted(root);cJSON_Delete(root);
    if (!s) return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"allocation failed");
    httpd_resp_set_type(req,"application/json");httpd_resp_set_hdr(req,"Cache-Control","no-store");
    esp_err_t err=httpd_resp_send(req,s,HTTPD_RESP_USE_STRLEN);free(s);return err;
}
static esp_err_t status(httpd_req_t *req) {
    if (!auth(req)) return ESP_OK;
    cJSON *root=cJSON_CreateObject();
    const esp_app_desc_t *app=esp_app_get_description();
    char build[17];for(unsigned i=0;i<8;i++)sprintf(build+2*i,"%02x",app->app_elf_sha256[i]);
#if CONFIG_HOMEHUB_EPAPER_I2C_CHAT
    cJSON_AddBoolToObject(root,"epaperReady",epaper_chat_is_ready());
#endif
    cJSON_AddNumberToObject(root,"apiVersion",2);cJSON_AddStringToObject(root,"build",build);
    cJSON_AddNumberToObject(root,"freeInternal",heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    cJSON_AddStringToObject(root,"name","XIAO Muse");cJSON_AddBoolToObject(root,"wifi",wifi_mgr_is_connected());
    cJSON_AddBoolToObject(root,"muse",muse_hatch_ready());cJSON_AddBoolToObject(root,"busy",xiao_reader_is_busy());
    cJSON_AddBoolToObject(root,"wake",xiao_wake_is_enabled());cJSON_AddNumberToObject(root,"freePsram",heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    cJSON *array=cJSON_AddArrayToObject(root,"messages");
    xSemaphoreTake(lock,portMAX_DELAY);
    for (unsigned i=0;i<count;i++) {cJSON *m=cJSON_CreateObject();cJSON_AddNumberToObject(m,"id",messages[i].id);cJSON_AddStringToObject(m,"role",messages[i].role);cJSON_AddStringToObject(m,"text",messages[i].text);cJSON_AddItemToArray(array,m);}
    xSemaphoreGive(lock);return json_reply(req,root);
}
static cJSON *body(httpd_req_t *req) {
    if (req->content_len<=0 || req->content_len>4096) return NULL;
    char *s=malloc(req->content_len+1);if (!s)return NULL;
    int off=0;while(off<req->content_len) { int n=httpd_req_recv(req,s+off,req->content_len-off);if(n<=0){free(s);return NULL;}off+=n; }
    s[off]=0;cJSON *root=cJSON_Parse(s);free(s);return root;
}
static esp_err_t settings(httpd_req_t *req) {
    if(!auth(req))return ESP_OK;
    cJSON *root=body(req),*wake=root?cJSON_GetObjectItem(root,"wake"):NULL;
    if(!cJSON_IsBool(wake)){cJSON_Delete(root);return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"wake boolean required");}
    xiao_wake_set_enabled(cJSON_IsTrue(wake));cJSON_Delete(root);
    root=cJSON_CreateObject();cJSON_AddBoolToObject(root,"ok",true);return json_reply(req,root);
}
static void capture_worker(void *arg) {
    (void)arg;
    int64_t start=esp_timer_get_time();
    // Let the wake listener release its mic buffers before camera allocation.
    vTaskDelay(pdMS_TO_TICKS(150));
    char *encoded=NULL;const char *error=NULL;
    unsigned char *jpeg=NULL;size_t n=0;
    if(xiao_sense_camera_capture_reader(&encoded,&error)) {
        size_t cap=strlen(encoded)/4*3+3;
        jpeg=heap_caps_malloc(cap,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!jpeg || mbedtls_base64_decode(jpeg,cap,&n,(unsigned char *)encoded,strlen(encoded))!=0) {
            free(jpeg);jpeg=NULL;error="decode failed";
        }
    }
    free(encoded);
    xSemaphoreTake(photo_lock,portMAX_DELAY);
    photo_data=jpeg;photo_len=n;photo_error=error;
    atomic_store(&photographing,false);
    xSemaphoreGive(photo_lock);
    ESP_LOGI(TAG,"capture job finished: ok=%d bytes=%u elapsed_ms=%lld",jpeg!=NULL,(unsigned)n,(esp_timer_get_time()-start)/1000);
    vTaskDeleteWithCaps(NULL);
}
static esp_err_t capture(httpd_req_t *req) {
    if(!auth(req))return ESP_OK;
    cJSON *input=body(req);
    if(!cJSON_IsObject(input)){cJSON_Delete(input);return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"JSON object required");}
    cJSON_Delete(input);
    if(xiao_reader_is_busy()) {httpd_resp_set_status(req,"409 Conflict");return httpd_resp_send(req,"Muse is busy",HTTPD_RESP_USE_STRLEN);}
    atomic_store(&photographing,true);
    xSemaphoreTake(photo_lock,portMAX_DELAY);
    free(photo_data);photo_data=NULL;photo_len=0;photo_error=NULL;++photo_job;
    xSemaphoreGive(photo_lock);
    if(xTaskCreateWithCaps(capture_worker,"reader_camera",8192,NULL,4,NULL,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)!=pdPASS) {
        atomic_store(&photographing,false);
        return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"capture worker unavailable");
    }
    cJSON *root=cJSON_CreateObject();cJSON_AddNumberToObject(root,"job",photo_job);
    httpd_resp_set_status(req,"202 Accepted");return json_reply(req,root);
}
static esp_err_t photo(httpd_req_t *req) {
    if(!auth(req))return ESP_OK;
    char job[16]={0};
    httpd_req_get_hdr_value_str(req,"X-Photo-Job",job,sizeof(job));
    if(!photo_job || strtoul(job,NULL,10)!=photo_job) {
        httpd_resp_set_status(req,"409 Conflict");return httpd_resp_send(req,"stale photo job",HTTPD_RESP_USE_STRLEN);
    }
    xSemaphoreTake(photo_lock,portMAX_DELAY);
    esp_err_t err;
    if(atomic_load(&photographing)) {
        httpd_resp_set_status(req,"202 Accepted");err=httpd_resp_send(req,"{}",2);
    } else if(!photo_data) {
        err=httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,photo_error?photo_error:"capture failed");
    } else {
        httpd_resp_set_type(req,"image/jpeg");httpd_resp_set_hdr(req,"Cache-Control","no-store");
        err=httpd_resp_send(req,(char *)photo_data,photo_len);
    }
    xSemaphoreGive(photo_lock);return err;
}
static esp_err_t chat(httpd_req_t *req) {
    if(!auth(req))return ESP_OK;
    if(atomic_load(&photographing) || !muse_hatch_ready() || xiao_tts_pending() || atomic_exchange(&busy,true)){httpd_resp_set_status(req,"409 Conflict");return httpd_resp_send(req,"Muse unavailable or busy",HTTPD_RESP_USE_STRLEN);}
    cJSON *root=body(req),*item=root?cJSON_GetObjectItem(root,"text"):NULL;
    if(!cJSON_IsString(item)||!item->valuestring[0]||strlen(item->valuestring)>3000){cJSON_Delete(root);atomic_store(&busy,false);return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"text required (max 3000 bytes)");}
    char *text=strdup(item->valuestring);
    if(!text){cJSON_Delete(root);atomic_store(&busy,false);return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"allocation failed");}
    xiao_reader_event("user",text);muse_hatch_text_turn(text);cJSON_Delete(root);
    root=cJSON_CreateObject();cJSON_AddBoolToObject(root,"accepted",true);return json_reply(req,root);
}
bool xiao_reader_console(const char *line) {
    if(strcmp(line,"reader_info"))return false;
    esp_netif_t *netif=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");esp_netif_ip_info_t ip={0};
    if(netif)esp_netif_get_ip_info(netif,&ip);
    printf("@reader_info {\"host\":\"" IPSTR "\",\"port\":8088,\"token\":\"%s\"}\n",IP2STR(&ip.ip),token);fflush(stdout);return true;
}
static esp_err_t dispatch(httpd_req_t *req) {
    int64_t start=esp_timer_get_time();
    httpd_resp_set_hdr(req,"Connection","close");
    esp_err_t (*handler)(httpd_req_t *)=req->user_ctx;
    esp_err_t err=handler(req);
    httpd_sess_trigger_close(req->handle,httpd_req_to_sockfd(req));
    if(strcmp(req->uri,"/v1/status") || err!=ESP_OK)
        ESP_LOGI(TAG,"%s result=%s elapsed_ms=%lld",req->uri,esp_err_to_name(err),(esp_timer_get_time()-start)/1000);
    return err;
}
void xiao_reader_api_start(void) {
    if(!config_get_str("reader_token",token,sizeof(token))||strlen(token)!=64){unsigned char rnd[32];esp_fill_random(rnd,sizeof(rnd));for(int i=0;i<32;i++)sprintf(token+2*i,"%02x",rnd[i]);if(!config_set_str("reader_token",token)){ESP_LOGE(TAG,"token storage failed");return;}}
    lock=xSemaphoreCreateMutex();photo_lock=xSemaphoreCreateMutex();messages=heap_caps_calloc(16,sizeof(*messages),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!lock||!photo_lock||!messages){ESP_LOGE(TAG,"API memory unavailable");return;}
    httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();cfg.server_port=8088;cfg.stack_size=12288;cfg.task_caps=MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT;cfg.max_open_sockets=2;cfg.lru_purge_enable=true;cfg.recv_wait_timeout=5;cfg.send_wait_timeout=10;
    httpd_handle_t server;
    if(httpd_start(&server,&cfg)!=ESP_OK){ESP_LOGE(TAG,"API start failed");return;}
    const httpd_uri_t routes[]={ {.uri="/v1/photo",.method=HTTP_GET,.handler=dispatch,.user_ctx=photo}, {.uri="/v1/status",.method=HTTP_GET,.handler=dispatch,.user_ctx=status}, {.uri="/v1/capture",.method=HTTP_POST,.handler=dispatch,.user_ctx=capture}, {.uri="/v1/chat",.method=HTTP_POST,.handler=dispatch,.user_ctx=chat}, {.uri="/v1/settings",.method=HTTP_POST,.handler=dispatch,.user_ctx=settings} };
    for(size_t i=0;i<sizeof(routes)/sizeof(routes[0]);i++)httpd_register_uri_handler(server,&routes[i]);
    ESP_LOGI(TAG,"Companion API started on port 8088");
}
