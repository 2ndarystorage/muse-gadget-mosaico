"""Regression checks for missing e-paper hardware and long TTS text."""
import ctypes
from datetime import datetime, timezone
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT = Path(__file__).resolve().parents[1]

class EpaperLifecycle(unittest.TestCase):
    def test_failed_initialization_and_live_publishers(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp)
            headers={
                'esp_heap_caps.h':'#pragma once\n#include <stdlib.h>\n#define MALLOC_CAP_SPIRAM 1\n#define MALLOC_CAP_8BIT 2\nstatic inline void *heap_caps_calloc(size_t n,size_t s,unsigned c) { return calloc(n,s); }\n',
                'esp_err.h':'#pragma once\ntypedef int esp_err_t;\n#define ESP_OK 0\n',
                'esp_log.h':'#define ESP_LOGE(...) ((void)0)\n#define ESP_LOGW(...) ((void)0)\n#define ESP_LOGI(...) ((void)0)\n',
                'sdkconfig.h':'#define CONFIG_HOMEHUB_VOICE 1\n#define CONFIG_HOMEHUB_EPAPER_I2C_SDA_GPIO 5\n#define CONFIG_HOMEHUB_EPAPER_I2C_SCL_GPIO 6\n#define CONFIG_HOMEHUB_EPAPER_I2C_ADDR 0x28\n#define CONFIG_HOMEHUB_EPAPER_I2C_FREQ_HZ 400000\n',
                'freertos/FreeRTOS.h':'''#pragma once
#include <stdint.h>
#include <stddef.h>
typedef void *TaskHandle_t;
typedef void *SemaphoreHandle_t;
#define portMAX_DELAY 0xffffffff
#define pdTRUE 1
#define pdPASS 1
#define pdMS_TO_TICKS(x) (x)
SemaphoreHandle_t xSemaphoreCreateMutex(void);
int xSemaphoreTake(SemaphoreHandle_t,unsigned);
int xSemaphoreGive(SemaphoreHandle_t);
int xTaskCreate(void (*)(void *),const char *,unsigned,void *,unsigned,TaskHandle_t *);
void vTaskDelete(TaskHandle_t);
void xTaskNotifyGive(TaskHandle_t);
unsigned ulTaskNotifyTake(int,unsigned);
void vTaskDelay(unsigned);
''',
                'freertos/semphr.h':'#include "FreeRTOS.h"\n',
                'freertos/task.h':'#include "FreeRTOS.h"\n',
            }
            for n,s in headers.items():
                p=d/n;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(s)
            harness=d/'lifecycle.c'
            harness.write_text('''#include <assert.h>
#include <stdlib.h>
#include "epaper_chat.c"
static int locked,deleted,notifications,fail_stage,body_pixels,first_user_y=-1;
void epaper_clock_text(char *out,size_t cap) { snprintf(out,cap,"11/23(月) 09:00:00"); }
static uint8_t fake_fb[EPAPER_FB_SIZE];
static int full_calls, window_calls, window_y[64], window_h[64], window_fail;
static uint32_t fake_generation=1,fake_played;
static bool fake_active=true,fake_started=true;
uint32_t voice_player_generation(void) { return fake_generation; }
uint32_t voice_player_played_frames(void) { return fake_played; }
bool voice_player_active(void) { return fake_active; }
bool voice_player_started(void) { return fake_started; }
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (void *)2; }
int xSemaphoreTake(SemaphoreHandle_t m,unsigned t) { assert(!locked);locked=1;return 1; }
int xSemaphoreGive(SemaphoreHandle_t m) { assert(locked);locked=0;return 1; }
int xTaskCreate(void (*f)(void *),const char *n,unsigned s,void *a,unsigned p,TaskHandle_t *h) { if(fail_stage==3) return 0; *h=(void *)1;return pdPASS; }
void vTaskDelete(TaskHandle_t h) { assert(!locked);deleted=1; }
void xTaskNotifyGive(TaskHandle_t h) { assert(locked && !deleted && h==(void *)1);notifications++; }
unsigned ulTaskNotifyTake(int c,unsigned t) { return 0; }
void vTaskDelay(unsigned t) {}
esp_err_t sc18is602_init(int sda,int scl,uint8_t a,int f) { return fail_stage==1 ? -1 : 0; }
esp_err_t epaper_epd154_init(int panel) { return fail_stage==2 ? -1 : 0; }
esp_err_t epaper_display_full(void) { full_calls++;return 0; }
void epaper_sleep(void) {}
uint8_t *epaper_framebuffer(void) { return fake_fb; }
esp_err_t epaper_display_window(int x,int y,int w,int h) {
 assert(x>=0 && !(x%8) && w>0 && !(w%8) && x+w<=EPAPER_WIDTH);
 assert(y>=0 && h>0 && y+h<=EPAPER_HEIGHT);
 if(window_calls<64) {window_y[window_calls]=y;window_h[window_calls]=h;}
 window_calls++;return window_fail ? -1 : 0;
}
void epaper_fb_clear(int c) { memset(fake_fb,c ? 255 : 0,sizeof(fake_fb)); }
void epaper_fb_draw_pixel(int x,int y,int c) {
 if(y>=CONTENT_Y && y<EPAPER_HEIGHT && c==EPAPER_BLACK) body_pixels++;
 if(x<0 || x>=EPAPER_WIDTH || y<0 || y>=EPAPER_HEIGHT)return;
 int i=y*(EPAPER_WIDTH/8)+x/8;uint8_t mask=0x80>>(x%8);
 if(c)fake_fb[i]|=mask;else fake_fb[i]&=~mask;
}
void epaper_fb_draw_rect(int x,int y,int w,int h,int c) {
 for(int i=x;i<=w;i++){epaper_fb_draw_pixel(i,y,c);epaper_fb_draw_pixel(i,h,c);}
 for(int j=y;j<=h;j++){epaper_fb_draw_pixel(x,j,c);epaper_fb_draw_pixel(w,j,c);}
}
void epaper_fb_fill_rect(int x,int y,int w,int h,int c) { if(w-x==33 && h-y==CHIP_H-1 && c==EPAPER_BLACK && first_user_y<0) first_user_y=y;for(int j=y;j<=h;j++)for(int i=x;i<=w;i++)epaper_fb_draw_pixel(i,j,c); }
muse_text_cjk_t muse_text_cjk(const char *s) { return 0; }
int main(int argc,char **argv) {
 fail_stage=atoi(argv[1]);epaper_chat_start();
 if(fail_stage==1 || fail_stage==2) { epaper_chat_task(NULL);assert(deleted && !s_task); }
 epaper_chat_post(true,"hello");epaper_chat_set_status("Thinking");
 assert(notifications==(fail_stage ? 0 : 2));
 s_snap_count=1;memset(s_snap[0].text,'A',MSG_TEXT_MAX-1);s_snap[0].text[MSG_TEXT_MAX-1]=0;
 render();assert(body_pixels>0);
 assert(text_width("読み上げ待ち")==96);
 assert(CONTENT_Y+7*LINE_PITCH+16<=EPAPER_HEIGHT);
 assert(text_width("11/22(日) 23:59:59")<=TEXT_W);
 epaper_chat_set_status("読み上げ待ち");assert(!strcmp(s_status,"読み上げ待ち"));
 int before=notifications;epaper_chat_set_status("読み上げ待ち");assert(notifications==before);
 s_snap_count=3;s_snap_speech_mode=false;first_user_y=-1;
 s_snap[0].from_user=true;strcpy(s_snap[0].text,"old");
 s_snap[1].from_user=false;strcpy(s_snap[1].text,"old answer");
 s_snap[2].from_user=true;strcpy(s_snap[2].text,"new question");
 render();assert(first_user_y==CONTENT_Y);
 s_display_valid=true;strcpy(s_drawn_clock,"11/22(日) 16:04:35");
 show_clock("11/22(日) 16:04:36");assert(!strcmp(s_drawn_clock,"11/22(日) 16:04:36"));
 show_clock("11/22(日) 16:05:00");assert(!strcmp(s_drawn_clock,"11/22(日) 16:05:00"));
 // A long-to-short update erases old pixels without a full panel refresh.
 s_ready=true;s_display_valid=false;s_msg_count=1;s_speech_mode=false;
 s_msgs[0].from_user=true;strcpy(s_msgs[0].text,"A long message that wraps over several lines on the screen.");
 show_now();int baseline=full_calls;assert(s_display_valid);
 uint8_t old_body[EPAPER_FB_SIZE];memcpy(old_body,fake_fb,sizeof(fake_fb));
 strcpy(s_msgs[0].text,"Hi");window_calls=0;show_now();
 assert(full_calls==baseline && window_calls>=2);
 bool body_update=false;for(int i=0;i<window_calls;i++)if(window_y[i]>=HEADER_H)body_update=true;
 assert(body_update && memcmp(old_body+CONTENT_Y*25,fake_fb+CONTENT_Y*25,EPAPER_FB_SIZE-CONTENT_Y*25));
 assert(!memcmp(fake_fb,s_displayed_fb,sizeof(fake_fb)));
 uint8_t captured[EPAPER_FB_SIZE];
 assert(!epaper_chat_capture(NULL,sizeof(captured)));
 assert(!epaper_chat_capture(captured,sizeof(captured)-1));
 assert(epaper_chat_capture(captured,sizeof(captured)));
 assert(!memcmp(captured,s_displayed_fb,sizeof(captured)));
 // Identical rendering needs no waveform, status-only changes avoid the body.
 window_calls=0;show_now();assert(!window_calls && full_calls==baseline);
 strcpy(s_status,"Listening");window_calls=0;show_now();assert(window_calls>=2);
 for(int i=0;i<window_calls;i++)assert(window_y[i]<HEADER_H && window_y[i]+window_h[i]<=HEADER_H);
 // A failed partial refresh must not be accepted as the displayed image.
 strcpy(s_status,"Thinking");window_fail=1;show_now();assert(!s_display_valid);assert(!epaper_chat_capture(captured,sizeof(captured)));
 window_fail=0;show_now();assert(s_display_valid && full_calls==baseline+1);
 s_ready=!fail_stage;
 assert(!epaper_chat_reply_needs_page("ok"));
 char focused[91];memset(focused,'A',90);focused[90]=0;strcpy(s_msgs[0].text,focused);
 assert(epaper_chat_reply_needs_page(focused));
 char text[4096]="",joined[4096]="",page[EPAPER_SPEECH_PAGE_BYTES];
 for(int i=0;i<30;i++) strcat(text,"日本語の文章です。次のページも読み上げます！🙂");
 size_t pos=0;int pages=0;
 while(epaper_chat_next_page(text,&pos,page,sizeof(page))) {
   line_span_t rows[9];assert(wrap_text(page,rows,9)<=8);
   assert(((unsigned char)page[0]&0xc0)!=0x80);strcat(joined,page);pages++;
 }
 assert(pages>1 && !strcmp(joined,text));
 if(!fail_stage && CONFIG_HOMEHUB_VOICE) {
   s_ready=true;
   assert(epaper_chat_schedule_page("page one",1,3,1,0,0));
   xSemaphoreTake(s_lock,0);assert(advance_speech_page());xSemaphoreGive(s_lock);
   assert(s_current_page.page==1 && s_speech_mode);
   assert(epaper_chat_schedule_page("page two",2,3,1,160000,0));
   fake_played=111999;
   xSemaphoreTake(s_lock,0);assert(!advance_speech_page());xSemaphoreGive(s_lock);
   fake_played=112000;
   xSemaphoreTake(s_lock,0);assert(advance_speech_page());xSemaphoreGive(s_lock);
   assert(s_current_page.page==2);
   s_snap_speech_mode=true;s_snap_page=s_current_page;body_pixels=0;
   render();assert(body_pixels>0);s_snap_speech_mode=false;
   assert(epaper_chat_schedule_page("old page",3,3,1,320000,160000));
   fake_generation=2;
   xSemaphoreTake(s_lock,0);assert(!advance_speech_page());xSemaphoreGive(s_lock);
   assert(!s_page_count);
   epaper_chat_set_status("Listening");assert(!s_speech_mode);
 }
 return 0;
}
''')
            binary=d/'lifecycle'
            result=subprocess.run(['cc','-std=c11','-I',str(d),'-I',str(ROOT/'main'),'-I',str(ROOT/'components/muse'),str(harness),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            for stage in (0,1,2,3):
                with self.subTest(failure_stage=stage):subprocess.run([str(binary),str(stage)],check=True,capture_output=True)
            cfg=d/'sdkconfig.h';cfg.write_text(cfg.read_text().replace('CONFIG_HOMEHUB_VOICE 1','CONFIG_HOMEHUB_VOICE 0'))
            result=subprocess.run(['cc','-std=c11','-I',str(d),'-I',str(ROOT/'main'),'-I',str(ROOT/'components/muse'),str(harness),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            subprocess.run([str(binary),'0'],check=True,capture_output=True)

class GoogleTTSSegments(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();d=Path(cls.tmp.name)
        source=(ROOT/'main/xiao_tts_google.c').read_text()
        helpers=source.split('#define SEGMENT_MAX 600',1)[1].split('void xiao_tts_google_speak(',1)[0]
        p=d/'segments.c';p.write_text('#include <string.h>\n#define SEGMENT_MAX 600\n'+helpers+'\nsize_t split_next(const char *t,size_t n,size_t *p,char *b) { return next_segment(t,n,p,b); }\n')
        so=d/'segments.so';subprocess.run(['cc','-shared','-fPIC',str(p),'-o',str(so)],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(so));cls.split=cls.lib.split_next
        cls.split.argtypes=[ctypes.c_char_p,ctypes.c_size_t,ctypes.POINTER(ctypes.c_size_t),ctypes.c_char_p];cls.split.restype=ctypes.c_size_t
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def segments(self,text):
        data=text.encode();pos=ctypes.c_size_t(0);out=[]
        while pos.value<len(data):
            before=pos.value;buf=ctypes.create_string_buffer(601);n=self.split(data,len(data),ctypes.byref(pos),buf)
            self.assertGreater(pos.value,before)
            if not n:break
            self.assertLessEqual(n,600);out.append(buf.raw[:n].decode('utf-8'))
        self.assertEqual(''.join(''.join(out).split()),''.join(text.split()));return out
    def test_long_multibyte_and_ascii_replies(self):
        for text in ['あいうえお漢字🙂'*400,'A'*7000,'これは長い回答です。次の文もあります！\n'*250]:
            with self.subTest(prefix=text[:10]):self.assertGreater(len(self.segments(text)),1)
    def test_short_and_blank_input(self):
        self.assertEqual(self.segments('こんにちは。'),['こんにちは。']);self.assertEqual(self.segments(' \n\t'),[])


class EpaperClock(unittest.TestCase):
    def test_jst_calendar_boundaries_and_unsynchronized_time(self):
        with tempfile.TemporaryDirectory() as tmp:
            so=Path(tmp)/'clock.so'
            subprocess.run(['cc','-shared','-fPIC',str(ROOT/'main/epaper_clock.c'),'-o',str(so)],check=True,capture_output=True)
            lib=ctypes.CDLL(str(so));fmt=lib.epaper_clock_text_at
            fmt.argtypes=[ctypes.c_int64,ctypes.c_char_p,ctypes.c_size_t]
            cases=[(None,'--/--(-) --:--:--'),
                   ('2026-11-21T15:05:00','11/22(日) 00:05:00'),
                   ('2026-11-22T14:59:00','11/22(日) 23:59:00'),
                   ('2026-11-22T15:00:00','11/23(月) 00:00:00'),
                   ('2026-11-30T15:00:00','12/01(火) 00:00:00'),
                   ('2024-02-28T15:00:00','02/29(木) 00:00:00'),
                   ('2026-12-31T15:00:00','01/01(金) 00:00:00')]
            for utc,expected in cases:
                with self.subTest(utc=utc):
                    epoch=int(datetime.fromisoformat(utc).replace(tzinfo=timezone.utc).timestamp()) if utc else 0
                    out=ctypes.create_string_buffer(40);fmt(epoch,out,len(out))
                    self.assertEqual(out.value.decode(),expected)


class XiaoVoiceEndpoint(unittest.TestCase):
    def test_silence_requires_audio_and_wall_time_and_resets_on_voice(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp);source=d/'endpoint.c';binary=d/'endpoint'
            source.write_text(r'''#include <assert.h>
#include "xiao_voice_endpoint.h"
int main(void) {
 xiao_voice_endpoint_t ep={0};
 for(int i=0;i<100;i++)assert(!xiao_voice_endpoint_tick(&ep,false,320,i*20000));
 assert(!xiao_voice_endpoint_tick(&ep,true,320,2000000));
 for(int i=1;i<85;i++)assert(!xiao_voice_endpoint_tick(&ep,false,320,2000000+i*20000));
 assert(xiao_voice_endpoint_tick(&ep,false,320,3700000));
 // Speech during a pause restarts the full 1.7 seconds.
 assert(!xiao_voice_endpoint_tick(&ep,true,320,3720000));
 for(int i=1;i<85;i++)assert(!xiao_voice_endpoint_tick(&ep,false,320,3720000+i*20000));
 assert(xiao_voice_endpoint_tick(&ep,false,320,5420000));
 // Rapidly consumed DMA backlog must not count as elapsed silence.
 ep=(xiao_voice_endpoint_t){0};xiao_voice_endpoint_tick(&ep,true,320,6000000);
 for(int i=1;i<=90;i++)assert(!xiao_voice_endpoint_tick(&ep,false,320,6000000+i*1000));
 assert(xiao_voice_endpoint_tick(&ep,false,320,7700000));
 // Long processing delay alone must not count as 1.7 seconds of audio.
 ep=(xiao_voice_endpoint_t){0};xiao_voice_endpoint_tick(&ep,true,320,8000000);
 assert(!xiao_voice_endpoint_tick(&ep,false,320,10000000));
 assert(!xiao_voice_endpoint_tick(&ep,false,320,12000000));
 return 0;
}
''')
            subprocess.run(['cc','-std=c11','-I',str(ROOT/'main'),str(source),'-o',str(binary)],check=True,capture_output=True)
            subprocess.run([str(binary)],check=True,capture_output=True)
