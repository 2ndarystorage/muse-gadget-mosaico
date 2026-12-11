// SPDX-License-Identifier: Apache-2.0
#include "lvgl.h"
#include "muse_photo_album.h"
#include "muse_photo_files.h"
#include "muse_photo_storage.h"
#include "muse_state.h"
#include "driver/jpeg_decode.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/time.h>
#include <inttypes.h>
LV_FONT_DECLARE(muse_font_jp_ui_16);
enum { EDGE=480, PREVIEW_SECONDS=10, MAX_JPEG=153600 };
typedef struct {int op;unsigned generation;uint8_t *jpeg;size_t len;char target[48];} job_t;
typedef struct {uint16_t *pixels;unsigned generation;bool preview,undo;char name[48];char text[160];} result_t;
static QueueHandle_t queue;
static SemaphoreHandle_t mutex;
static atomic_uint generation,photo_count;
static atomic_int ui_request;
static atomic_bool visible;
static atomic_bool last_saved;
static lv_obj_t *avatar_layer;
static result_t pending;
static uint16_t *shown;
static lv_obj_t *panel,*image,*label,*older,*newer,*delete_button,*undo_button,*delete_dialog;
static char shown_name[48],delete_target[48];
static bool ui_busy;
static lv_image_dsc_t descriptor;
static int64_t expires;
static char last_deleted[48];
static char current[48]; /* worker-owned */
static bool gallery;
static bool select_photo(int direction,char *name,int *position,int *total) {
    bool ok=muse_photo_files_select(MUSE_PHOTO_DIR,current,direction,name,position,total);
    atomic_store(&photo_count,*total);return ok;
}
static bool save_jpeg(const uint8_t *jpeg,size_t len) {
    bool ok=muse_photo_files_save(MUSE_PHOTO_DIR,jpeg,len);
    if(ok)ok=muse_photo_storage_sync()==ESP_OK;
    int position=0,total=0;char name[48];
    muse_photo_files_select(MUSE_PHOTO_DIR,"",0,name,&position,&total);
    atomic_store(&photo_count,total);
    ESP_LOGI("muse.photos","capture save=%s bytes=%u",ok?"ok":"failed",(unsigned)len);
    return ok;
}
static uint16_t *decode(const uint8_t *jpeg,size_t len) {
    jpeg_decode_picture_info_t info;
    if(jpeg_decoder_get_info(jpeg,len,&info)!=ESP_OK || !info.width || !info.height ||
        info.width>2048 || info.height>2048)return NULL;
    unsigned stride=(info.width+15)&~15,rows=(info.height+15)&~15;
    jpeg_decode_memory_alloc_cfg_t mem={.buffer_direction=JPEG_DEC_ALLOC_OUTPUT_BUFFER};
    size_t cap=0;uint8_t *raw=jpeg_alloc_decoder_mem((size_t)stride*rows*2,&mem,&cap);
    uint16_t *out=heap_caps_calloc(EDGE*EDGE,2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    jpeg_decoder_handle_t dec=NULL;
    jpeg_decode_engine_cfg_t engine={.timeout_ms=1000};
    bool ok=raw && out && jpeg_new_decoder_engine(&engine,&dec)==ESP_OK;
    uint32_t got=0;
    jpeg_decode_cfg_t config={.output_format=JPEG_DECODE_OUT_FORMAT_RGB565,
        .rgb_order=JPEG_DEC_RGB_ELEMENT_ORDER_RGB,.conv_std=JPEG_YUV_RGB_CONV_STD_BT601};
    if(ok)ok=jpeg_decoder_process(dec,&config,jpeg,len,raw,cap,&got)==ESP_OK && got>=(size_t)stride*rows*2;
    if(ok) {
        unsigned w=EDGE,h=EDGE;
        if(info.width>info.height)h=info.height*EDGE/info.width;else w=info.width*EDGE/info.height;
        unsigned x0=(EDGE-w)/2,y0=(EDGE-h)/2;
        for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++) {
            size_t at=((size_t)(y*info.height/h)*stride+x*info.width/w)*2;
            out[(y+y0)*EDGE+x+x0]=(uint16_t)(raw[at]<<8|raw[at+1]);
        }
    }
    if(dec)jpeg_del_decoder_engine(dec);
    free(raw);
    if(!ok){free(out);out=NULL;}
    return out;
}
static void worker(void *unused) {
    (void)unused;job_t j;
    while(xQueueReceive(queue,&j,portMAX_DELAY)) {
        result_t r={.generation=j.generation,.preview=j.op==1};
        if(j.op==2)current[0]=0;
        bool leased=muse_photo_storage_lock(15000);
        bool storage=leased && muse_photo_storage_mount()==ESP_OK;
        if(j.op==1) {
            bool saved=storage && save_jpeg(j.jpeg,j.len);
            atomic_store(&last_saved,saved);

            snprintf(r.text,sizeof(r.text),"%s · 10秒で戻ります",saved?"保存しました":"保存できませんでした");
        } else if(!storage)snprintf(r.text,sizeof(r.text),"画像フォルダを開けません");
        else {
            bool changed=true;
            const char *notice="";
            if(j.op==5) {
                changed=muse_photo_files_delete(MUSE_PHOTO_DIR,j.target);
                if(changed) {snprintf(last_deleted,sizeof(last_deleted),"%s",j.target);snprintf(current,sizeof(current),"%s",j.target);notice="削除しました · ";}
                else notice="削除できませんでした · ";
            } else if(j.op==6) {
                changed=last_deleted[0] && muse_photo_files_restore(MUSE_PHOTO_DIR,last_deleted);
                if(changed) {snprintf(current,sizeof(current),"%s",last_deleted);last_deleted[0]=0;notice="元に戻しました · ";}
                else notice="元に戻せませんでした · ";
            }
            if(!last_deleted[0]) {
                char trash[128],name[48];int pos=0,count=0;
                snprintf(trash,sizeof(trash),MUSE_PHOTO_DIR "/.trash");
                if(muse_photo_files_select(trash,"",0,name,&pos,&count))snprintf(last_deleted,sizeof(last_deleted),"%s",name);
            }
            char name[48];int position=0,total=0;
            int direction=j.op==3 || j.op==5?1:j.op==4?-1:j.op==6 && changed?2:0;
            bool found=select_photo(direction,name,&position,&total);
            atomic_store(&photo_count,total);
            if(!found){current[0]=0;snprintf(r.text,sizeof(r.text),"%s保存した画像はありません",notice);}
            else {
                snprintf(current,sizeof(current),"%s",name);snprintf(r.name,sizeof(r.name),"%s",name);
                char path[128];snprintf(path,sizeof(path),MUSE_PHOTO_DIR "/%s",name);
                FILE *f=fopen(path,"rb");
                if(f) {
                    if(fseek(f,0,SEEK_END)==0){long n=ftell(f);rewind(f);
                        if(n>0 && n<=MAX_JPEG){j.len=n;j.jpeg=heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
                            if(j.jpeg && fread(j.jpeg,1,n,f)!=(size_t)n){free(j.jpeg);j.jpeg=NULL;}}
                    }fclose(f);
                }
                snprintf(r.text,sizeof(r.text),"%s画像 %d / %d",notice,position,total);
            }
            r.undo=last_deleted[0]!=0;
        }
        if(j.generation==atomic_load(&generation) && j.jpeg)r.pixels=decode(j.jpeg,j.len);
        free(j.jpeg);
        if(leased) {
            esp_err_t idle=muse_photo_storage_idle();
            if(idle!=ESP_OK)ESP_LOGE("muse.photos","storage DMA release failed: %s",esp_err_to_name(idle));
            muse_photo_storage_unlock();
        }
        if(!r.pixels && j.op!=1 && storage && current[0])snprintf(r.text,sizeof(r.text),"画像を開けません");
        xSemaphoreTake(mutex,portMAX_DELAY);free(pending.pixels);pending=r;xSemaphoreGive(mutex);
    }
}
static void request_target(int op,const char *target) {
    if(!queue || ui_busy)return;
    job_t j={.op=op,.generation=atomic_fetch_add(&generation,1)+1};
    if(target)snprintf(j.target,sizeof(j.target),"%s",target);
    if(xQueueSend(queue,&j,0)!=pdTRUE){lv_label_set_text(label,"処理中です。もう一度お試しください");return;}
    ui_busy=true;gallery=true;expires=0;lv_obj_move_foreground(panel);lv_label_set_text(label,"画像を読み込み中…");
    lv_obj_remove_flag(panel,LV_OBJ_FLAG_HIDDEN);atomic_store(&visible,true);muse_state_set_asleep(false);
}
static void request(int op){request_target(op,NULL);}
static void close_album(lv_event_t *e) {
    (void)e;atomic_fetch_add(&generation,1);expires=0;gallery=false;ui_busy=false;
    if(delete_dialog){lv_msgbox_close(delete_dialog);delete_dialog=NULL;}
    atomic_store(&visible,false);
    lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);lv_image_set_src(image,NULL);free(shown);shown=NULL;
}
static void browse(lv_event_t *e){request((int)(intptr_t)lv_event_get_user_data(e));}
static void dismiss_delete(lv_event_t *e){(void)e;if(delete_dialog){lv_msgbox_close(delete_dialog);delete_dialog=NULL;}}
static void confirm_delete(lv_event_t *e){(void)e;request_target(5,delete_target);dismiss_delete(NULL);}
static void ask_delete(lv_event_t *e) {
    (void)e;if(ui_busy || !shown_name[0] || delete_dialog)return;
    snprintf(delete_target,sizeof(delete_target),"%s",shown_name);
    delete_dialog=lv_msgbox_create(NULL);
    lv_obj_set_width(delete_dialog,440);
    lv_obj_t *title=lv_msgbox_add_title(delete_dialog,"画像を削除");lv_obj_set_style_text_font(title,&muse_font_jp_ui_16,0);
    lv_obj_t *body=lv_msgbox_add_text(delete_dialog,"この画像を削除しますか？\n削除後も「元に戻す」で戻せます。");lv_obj_set_style_text_font(body,&muse_font_jp_ui_16,0);
    lv_obj_t *cancel=lv_msgbox_add_footer_button(delete_dialog,"キャンセル");
    lv_obj_t *ok=lv_msgbox_add_footer_button(delete_dialog,"削除する");
    lv_obj_set_style_text_font(cancel,&muse_font_jp_ui_16,0);lv_obj_set_style_text_font(ok,&muse_font_jp_ui_16,0);
    lv_obj_add_event_cb(cancel,dismiss_delete,LV_EVENT_CLICKED,NULL);lv_obj_add_event_cb(ok,confirm_delete,LV_EVENT_CLICKED,NULL);
}
static lv_obj_t *button(lv_obj_t *parent,const char *text,int x,int op) {
    lv_obj_t *b=lv_button_create(parent);lv_obj_set_size(b,104,48);lv_obj_align(b,LV_ALIGN_BOTTOM_LEFT,x,-12);
    lv_obj_set_style_bg_color(b,lv_color_hex(0x15243a),0);lv_obj_set_style_bg_opa(b,LV_OPA_90,0);
    lv_obj_t *t=lv_label_create(b);lv_obj_set_style_text_font(t,&muse_font_jp_ui_16,0);lv_label_set_text(t,text);lv_obj_center(t);
    lv_obj_add_event_cb(b,op?browse:close_album,LV_EVENT_CLICKED,(void *)(intptr_t)op);return b;
}
void muse_photo_album_build(lv_obj_t *face,lv_obj_t *avatar) {
    avatar_layer=avatar;
    mutex=xSemaphoreCreateMutex();queue=xQueueCreate(4,sizeof(job_t));
    if(!mutex || !queue || xTaskCreate(worker,"photo_album",6144,NULL,3,NULL)!=pdPASS){queue=NULL;return;}
    panel=lv_obj_create(face);lv_obj_remove_style_all(panel);lv_obj_set_size(panel,EDGE,EDGE);
    lv_obj_set_style_bg_color(panel,lv_color_black(),0);lv_obj_set_style_bg_opa(panel,LV_OPA_COVER,0);
    lv_obj_remove_flag(panel,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);
    image=lv_image_create(panel);lv_obj_center(image);
    label=lv_label_create(panel);lv_obj_set_width(label,456);lv_obj_align(label,LV_ALIGN_TOP_MID,0,12);
    lv_obj_set_style_text_font(label,&muse_font_jp_ui_16,0);lv_obj_set_style_text_color(label,lv_color_white(),0);
    lv_obj_set_style_bg_color(label,lv_color_hex(0x101a2c),0);lv_obj_set_style_bg_opa(label,LV_OPA_90,0);
    newer=button(panel,"新しい画像",12,4);older=button(panel,"古い画像",124,3);
    delete_button=button(panel,"削除",240,0);
    lv_obj_remove_event_cb(delete_button,close_album);lv_obj_add_event_cb(delete_button,ask_delete,LV_EVENT_CLICKED,NULL);
    button(panel,"閉じる",364,0);
    undo_button=button(panel,"元に戻す",240,6);lv_obj_align(undo_button,LV_ALIGN_BOTTOM_LEFT,240,-68);
    lv_obj_add_flag(undo_button,LV_OBJ_FLAG_HIDDEN);
}
void muse_photo_album_capture(const uint8_t *jpeg,size_t len) {
    if(!queue || !jpeg || !len || len>MAX_JPEG)return;
    uint8_t *copy=heap_caps_malloc(len,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!copy)return;
    memcpy(copy,jpeg,len);
    job_t j={.op=1,.generation=atomic_fetch_add(&generation,1)+1,.jpeg=copy,.len=len};
    if(xQueueSend(queue,&j,0)!=pdTRUE){free(copy);ESP_LOGE("muse.photos","capture queue full; photo not saved");}
}
void muse_photo_album_open(void){atomic_store(&ui_request,2);}
void muse_photo_album_close(void){atomic_store(&ui_request,-1);}
bool muse_photo_album_visible(void){return atomic_load(&visible);}
void muse_photo_album_tick(void) {
    if(!panel)return;
    int command=atomic_exchange(&ui_request,0);
    if(command==-1)close_album(NULL);
    else if(command==2)request(2);
    if(xSemaphoreTake(mutex,0)==pdTRUE) {
        result_t r=pending;memset(&pending,0,sizeof(pending));xSemaphoreGive(mutex);
        if(r.generation && r.generation==atomic_load(&generation)) {
            ui_busy=false;
            if(delete_dialog){lv_msgbox_close(delete_dialog);delete_dialog=NULL;}
            snprintf(shown_name,sizeof(shown_name),"%s",r.name);
            lv_image_set_src(image,NULL);free(shown);shown=r.pixels;r.pixels=NULL;
            if(shown) {
                descriptor=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RGB565,
                    .w=EDGE,.h=EDGE,.stride=EDGE*2},.data_size=EDGE*EDGE*2,.data=(const uint8_t *)shown};
                lv_image_set_src(image,&descriptor);
            }
            lv_label_set_text(label,r.text);gallery=!r.preview;
            lv_obj_set_flag(delete_button,LV_OBJ_FLAG_HIDDEN,r.preview);
            lv_obj_set_state(delete_button,LV_STATE_DISABLED,!shown_name[0]);
            lv_obj_set_flag(undo_button,LV_OBJ_FLAG_HIDDEN,r.preview || !r.undo);
            lv_obj_set_flag(newer,LV_OBJ_FLAG_HIDDEN,r.preview);lv_obj_set_flag(older,LV_OBJ_FLAG_HIDDEN,r.preview);
            lv_obj_remove_flag(panel,LV_OBJ_FLAG_HIDDEN);atomic_store(&visible,true);
            if(r.preview)lv_obj_move_to_index(panel,lv_obj_get_index(avatar_layer)+1);
            else lv_obj_move_foreground(panel);
            expires=r.preview?esp_timer_get_time()+PREVIEW_SECONDS*1000000:0;muse_state_set_asleep(false);
        }
        free(r.pixels);
    }
    if(!gallery && expires && esp_timer_get_time()>=expires)close_album(NULL);
}

unsigned muse_photo_album_count(void){return atomic_load(&photo_count);}
bool muse_photo_album_saved(void){return atomic_load(&last_saved);}
