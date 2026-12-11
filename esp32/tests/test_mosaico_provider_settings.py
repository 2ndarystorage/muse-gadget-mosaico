from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class ProviderSettingsTest(unittest.TestCase):
    def test_provider_bounds_and_key_model_persistence(self):
        s=(ROOT/'components/muse/muse_settings.c').read_text()
        code=s[s.index('int muse_settings_chat_provider(void)'):s.index('int muse_settings_visual_background(void)')]
        pre=r'''
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef int esp_err_t;
#define ESP_OK 0
#define MUSE_CHAT_MUSE 0
#define MUSE_CHAT_OPENAI 1
#define MUSE_TTS_GOOGLE 0
#define MUSE_TTS_NONE 2
#define portMAX_DELAY -1
#define LOCKED(body) do {body;} while(0)
static void *s_lock=(void *)1;
static int s_nvs, save_count, fail;
static int s_news_count=3,s_news_region,s_visual_scene;
#define MUSE_VISUAL_SCENE_COUNT 5
static uint8_t s_chat_provider,s_tts_provider;
static char s_openai_key[512],s_openai_model[64]="gpt-4.1-mini";
static void xSemaphoreTake(void *p,int n) {(void)p;(void)n;}
static void xSemaphoreGive(void *p) {(void)p;}
static void save_u8(const char *key,int v) {(void)key;(void)v;save_count++;}
static esp_err_t nvs_set_str(int n,const char *key,const char *v) {(void)n;(void)key;(void)v;return fail;}
static esp_err_t nvs_commit(int n) {(void)n;return fail;}
'''
        main=r'''
int main(void) {
 assert(muse_settings_chat_provider()==0 && muse_settings_tts_provider()==0);
 muse_settings_set_chat_provider(1);muse_settings_set_tts_provider(2);
 assert(muse_settings_chat_provider()==1 && muse_settings_tts_provider()==2 && save_count==2);
 muse_settings_set_chat_provider(2);muse_settings_set_tts_provider(-1);muse_settings_set_tts_provider(3);
 assert(save_count==2);
 assert(!muse_settings_set_openai_key(0) && !muse_settings_set_openai_key("") && !muse_settings_set_openai_key("bad key"));
 assert(muse_settings_set_openai_key("test-key") && muse_settings_openai_configured());
 char key[512];muse_settings_openai_key(key,sizeof(key));assert(!strcmp(key,"test-key"));
 fail=1;assert(!muse_settings_set_openai_key("replacement"));
 muse_settings_openai_key(key,sizeof(key));assert(!strcmp(key,"test-key"));fail=0;
 muse_settings_set_news_count(1);muse_settings_set_news_region(0);muse_settings_set_visual_scene(4);
 assert(muse_settings_news_count()==1 && muse_settings_news_region()==0 && muse_settings_visual_scene()==4);
 assert(!muse_settings_set_openai_model("bad/model"));assert(muse_settings_set_openai_model("gpt-4.1-mini"));
 fail=1;assert(!muse_settings_set_openai_model("other"));
 muse_settings_openai_model(key,sizeof(key));assert(!strcmp(key,"gpt-4.1-mini"));fail=0;
 memset(key,'x',511);key[511]=0;assert(muse_settings_set_openai_key(key));
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp);(d/'test.c').write_text(pre+code+main)
            result=subprocess.run(['clang','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(d/'test.c'),'-o',str(d/'run')],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            subprocess.run([str(d/'run')],check=True,capture_output=True,timeout=10)
