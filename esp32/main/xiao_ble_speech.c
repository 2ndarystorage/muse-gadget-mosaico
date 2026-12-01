#include "sdkconfig.h"
#if CONFIG_HOMEHUB_VOICE_BOARD_XIAO_SENSE && CONFIG_HOMEHUB_BLE_PERSISTENT
#include "xiao_ble_speech.h"
#include "xiao_ble_packet.h"
#include "xiao_reader_api.h"
#include "xiao_tts.h"
#include "voice_player.h"
#include "voice.h"
#include "wifi_mgr.h"
#include "epaper_chat.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "freertos/idf_additions.h"
#include "host/ble_hs.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
static xiao_ble_packet_t *packet;
static QueueHandle_t queue;
static SemaphoreHandle_t status_lock;
static uint16_t *status_handle;
static _Atomic uint16_t connection=BLE_HS_CONN_HANDLE_NONE;
static char status[24]="00000000:ready";
typedef struct {uint32_t id;char *text;} job_t;
static void publish(uint32_t id,const char *state) {
    char msg[24];snprintf(msg,sizeof(msg),"%08x:%s",(unsigned)id,state);
    xSemaphoreTake(status_lock,portMAX_DELAY);strcpy(status,msg);xSemaphoreGive(status_lock);
    uint16_t conn=atomic_load(&connection);
    if(conn!=BLE_HS_CONN_HANDLE_NONE && status_handle && *status_handle) {
        struct os_mbuf *om=ble_hs_mbuf_from_flat(msg,strlen(msg));
        if(om)ble_gatts_notify_custom(conn,*status_handle,om);
    }
    ESP_LOGI("xiao.ble_speech","job=%08x state=%s",(unsigned)id,state);
}
static void worker(void *arg) {
    (void)arg;job_t job;
    for(;;) {
        xQueueReceive(queue,&job,portMAX_DELAY);
        voice_player_begin();uint32_t generation=voice_player_generation();
#if CONFIG_HOMEHUB_EPAPER_I2C_CHAT
        epaper_chat_post(true,"iPhoneからの文章");epaper_chat_post(false,job.text);
#endif
        bool ok=xiao_tts_submit(job.text),started=false;
        for(unsigned ms=0;ok && xiao_tts_pending() && ms<300000;ms+=20) {
            if(voice_player_generation()!=generation || !voice_player_active()){ok=false;break;}
            if(!started && voice_player_started()){publish(job.id,"speaking");started=true;}
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        ok=ok && !xiao_tts_pending() && voice_player_generation()==generation;
        if(ok) {
            voice_player_end();bool finished=false;
            for(unsigned ms=0;ms<30000;ms+=20) {
                if(voice_player_generation()!=generation) {ok=false;break;}
                if(!started && voice_player_started()) {publish(job.id,"speaking");started=true;}
                if(voice_player_wait(20)) {finished=true;break;}
            }
            ok=ok && finished && voice_player_started() && voice_player_played_frames()>0;
        }
        if(!ok && voice_player_generation()==generation)voice_player_stop();
        free(job.text);xiao_reader_busy(false);publish(job.id,ok ? "done" : "failed");
    }
}
void xiao_ble_speech_security(void) {
    ble_hs_cfg.sm_io_cap=BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding=0;ble_hs_cfg.sm_sc=1;
}
void xiao_ble_speech_init(uint16_t *handle) {
    status_handle=handle;status_lock=xSemaphoreCreateMutex();
    packet=heap_caps_calloc(1,sizeof(*packet),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    queue=xQueueCreate(1,sizeof(job_t));
    if(!status_lock || !packet || !queue ||
       xTaskCreateWithCaps(worker,"ble_speech",8192,NULL,4,NULL,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)!=pdPASS) {
        if(queue) vQueueDelete(queue);
        queue=NULL;
        if(packet) {xiao_ble_packet_reset(packet);free(packet);packet=NULL;}
        if(status_lock) {vSemaphoreDelete(status_lock);status_lock=NULL;}
        ESP_LOGE("xiao.ble_speech","worker unavailable");
    }
}
int xiao_ble_speech_read(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctx,void *arg) {
    (void)conn;(void)attr;(void)arg;
    if(!status_lock || ctx->op!=BLE_GATT_ACCESS_OP_READ_CHR)return BLE_ATT_ERR_UNLIKELY;
    char msg[24];xSemaphoreTake(status_lock,portMAX_DELAY);strcpy(msg,status);xSemaphoreGive(status_lock);
    return os_mbuf_append(ctx->om,msg,strlen(msg)) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
}
int xiao_ble_speech_write(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctx,void *arg) {
    (void)conn;(void)attr;(void)arg;
    if(!queue || !packet)return BLE_ATT_ERR_INSUFFICIENT_RES;
    if(ctx->op!=BLE_GATT_ACCESS_OP_WRITE_CHR)return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    uint8_t bytes[512];uint16_t n=0;
    if(ble_hs_mbuf_to_flat(ctx->om,bytes,sizeof(bytes),&n))return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    if(n && bytes[0]==1) {
        if(xiao_reader_is_busy() || (packet->expected && atomic_load(&connection)!=conn))
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        atomic_store(&connection,conn);
    } else if(atomic_load(&connection)!=conn) return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
    int result=xiao_ble_packet_feed(packet,bytes,n);
    if(result<0) {
        ESP_LOGW("xiao.ble_speech","frame rejected op=%u bytes=%u",n?bytes[0]:0,n);
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
    if(!result)return 0;
    uint32_t id=packet->job;
    if(!xiao_reader_token_matches(packet->bytes,64)) {
        ESP_LOGW("xiao.ble_speech","device token rejected");
        xiao_ble_packet_reset(packet);return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
    }
    if(!voice_player_ready() || !xiao_tts_ready() || !wifi_mgr_is_connected() || voice_recording() || !xiao_reader_try_busy()) {
        ESP_LOGW("xiao.ble_speech","unavailable wifi=%d voice=%d tts=%d recording=%d busy=%d",
                 wifi_mgr_is_connected(),voice_player_ready(),xiao_tts_ready(),voice_recording(),xiao_reader_is_busy());
        xiao_ble_packet_reset(packet);return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    job_t job={.id=id,.text=strdup((char *)packet->bytes+64)};
    xiao_ble_packet_reset(packet);
    if(!job.text) {xiao_reader_busy(false);return BLE_ATT_ERR_INSUFFICIENT_RES;}
    publish(id,"accepted");
    if(xQueueSend(queue,&job,0)!=pdTRUE) {
        free(job.text);xiao_reader_busy(false);publish(id,"failed");return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return 0;
}
void xiao_ble_speech_gap(struct ble_gap_event *event) {
    if(event->type==BLE_GAP_EVENT_CONNECT)
        ESP_LOGI("xiao.ble_speech","BLE connect status=%d",event->connect.status);
    if(event->type==BLE_GAP_EVENT_ENC_CHANGE)
        ESP_LOGI("xiao.ble_speech","BLE encryption status=%d",event->enc_change.status);
    if(event->type==BLE_GAP_EVENT_DISCONNECT)
        ESP_LOGI("xiao.ble_speech","BLE disconnected reason=%d",event->disconnect.reason);
    if(event->type==BLE_GAP_EVENT_DISCONNECT &&
       atomic_load(&connection)==event->disconnect.conn.conn_handle) {
        atomic_store(&connection,BLE_HS_CONN_HANDLE_NONE);
        if(packet)xiao_ble_packet_reset(packet);
    }
}
#endif
