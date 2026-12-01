"""Production display buffer allocation and pixel layout with PSRAM fakes."""
from pathlib import Path
import subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
class EpaperBuffers(unittest.TestCase):
 def test_psram_buffers_failure_reuse_and_v1_v2_pixels(self):
  with tempfile.TemporaryDirectory() as tmp:
   d=Path(tmp)
   headers={
    'sdkconfig.h':'#define CONFIG_SPIRAM 1\n',
    'esp_err.h':'#pragma once\ntypedef int esp_err_t;\n#define ESP_OK 0\n#define ESP_FAIL -1\n#define ESP_ERR_TIMEOUT -2\n#define ESP_ERR_INVALID_ARG -3\n#define ESP_ERR_NO_MEM -4\nstatic inline const char *esp_err_to_name(int e){return "error";}\n',
    'esp_log.h':'#define ESP_LOGI(...) ((void)0)\n#define ESP_LOGW(...) ((void)0)\n#define ESP_LOGE(...) ((void)0)\n',
    'esp_check.h':'#include "esp_err.h"\n#define ESP_RETURN_ON_ERROR(x,...) do {int e=(x);if(e)return e;}while(0)\n',
    'esp_heap_caps.h':'#include <stddef.h>\n#define MALLOC_CAP_8BIT 1\n#define MALLOC_CAP_SPIRAM 2\n#define MALLOC_CAP_INTERNAL 4\nvoid *heap_caps_malloc(size_t n,unsigned caps);\n',
    'freertos/FreeRTOS.h':'#pragma once\n#include <stdbool.h>\n#define pdMS_TO_TICKS(x) (x)\n',
    'freertos/task.h':'void vTaskDelay(unsigned t);\n'}
   for name,text in headers.items():
    p=d/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text)
   source=d/'buffers.c';source.write_text(r'''#include <assert.h>
#include "epaper_epd154.c"
static bool fail_alloc;
static int allocations;
void *heap_caps_malloc(size_t n,unsigned caps){assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));assert(n==EPAPER_FB_SIZE);if(fail_alloc)return NULL;allocations++;return malloc(n);}
void vTaskDelay(unsigned t){}
esp_err_t sc18is602_gpio_write(int p,int value){return 0;}
int sc18is602_gpio_read(int p){return 0;}
esp_err_t sc18is602_spi_write(const uint8_t *data,size_t n){assert(data && n);return 0;}
int main(void){
 fail_alloc=true;assert(epaper_epd154_init(EPAPER_PANEL_V1)==ESP_ERR_NO_MEM);
 fail_alloc=false;assert(epaper_epd154_init(EPAPER_PANEL_V1)==0);assert(allocations==1 && !s_rev);
 epaper_fb_clear(EPAPER_WHITE);for(int i=0;i<EPAPER_FB_SIZE;i++)assert(s_fb[i]==255);
 epaper_fb_draw_pixel(0,0,EPAPER_BLACK);epaper_fb_draw_pixel(199,199,EPAPER_BLACK);
 assert(s_fb[0]==0x7f && s_fb[EPAPER_FB_SIZE-1]==0xfe);
 assert(epaper_display_full()==0);assert(epaper_display_window(128,0,32,18)==0);
 assert(epaper_epd154_init(EPAPER_PANEL_V1)==0 && allocations==1);
 assert(epaper_epd154_init(EPAPER_PANEL_V2)==0 && allocations==2);
 const uint8_t *rev=fb_for_v2();assert(rev[24]==0xfe && rev[199*25]==0x7f);
 assert(epaper_display_full()==0);
 free(s_fb);free(s_rev);return 0;
}''')
   exe=d/'buffers'
   result=subprocess.run(['cc','-std=c11','-I',str(d),'-I',str(ROOT/'main'),str(source),'-o',str(exe)],capture_output=True,text=True)
   self.assertEqual(result.returncode,0,result.stderr)
   subprocess.run([str(exe)],check=True,capture_output=True)
