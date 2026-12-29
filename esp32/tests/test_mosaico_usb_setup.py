from pathlib import Path
import subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
FAKES=r'''
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_INVALID_ARG 1
#define ESP_ERR_NO_MEM 2
#define MUSE_SSID_MAX 32
#define MUSE_PASS_MAX 64
#define MUSE_HOST_MAX 63
#define MUSE_VM_MAX 63
#define MUSE_TOKEN_MAX 1023
typedef struct{const uint8_t *payload;size_t payload_size;}esp_iris_rpc_request_t;
typedef struct{int state;char ssid[33],ip[16],detail[40];}muse_wifi_status_t;
typedef struct{char ssid[33];int rssi;bool secure;}muse_wifi_ap_t;
void muse_wifi_status(muse_wifi_status_t*);
void muse_settings_openai_model(char*,size_t);
void muse_settings_hatch_host(char*);
void muse_settings_hatch_vm(char*);
bool muse_link_hatch_linked(void);
bool muse_link_sdk_token_changed(void);
const char *muse_link_sdk_token(void);
size_t muse_settings_hatch_token_len(void);
bool muse_settings_openai_configured(void);
#define MUSE_QWEN_REGION_COUNT 5
bool muse_settings_glm_configured(void);
bool muse_settings_gemini_configured(void);
bool muse_settings_set_gemini_key(const char*);
bool muse_settings_qwen_configured(void);
bool muse_settings_set_glm_key(const char*);
bool muse_settings_set_qwen_key(const char*);
void muse_settings_qwen_workspace(char*,size_t);
void muse_settings_qwen_model(char*,size_t);
int muse_settings_qwen_region(void);
bool muse_settings_set_qwen_workspace(const char*);
bool muse_settings_set_qwen_model(const char*);
void muse_settings_set_qwen_region(int);
bool muse_settings_deepseek_configured(void);
bool muse_settings_claude_configured(void);
bool muse_settings_google_tts_configured(void);
int muse_settings_chat_provider(void);
int muse_settings_tts_provider(void);
bool muse_settings_speaker_on(void);
int muse_settings_volume(void);
int muse_settings_brightness(void);
int muse_settings_sleep_s(void);
bool muse_wakeword_enabled(void);
bool muse_wifi_scanning(void);
int muse_wifi_scan_results(muse_wifi_ap_t*,int,uint32_t*);
int muse_wifi_scan(void);
typedef struct{int state;char detail[48],vm_id[64];}muse_hatch_status_t;
void muse_hatch_status(muse_hatch_status_t*);
void muse_hatch_test(void);
bool muse_voice_camera(void);
void muse_openai_chat_status(char*,size_t);
int muse_settings_visual_scene(void);
void muse_settings_set_visual_scene(int);
bool muse_settings_set_openai_key(const char*);
bool muse_settings_set_deepseek_key(const char*);
bool muse_settings_set_claude_key(const char*);
bool muse_settings_set_google_tts_key(const char*);
esp_err_t muse_settings_set_hatch_token(const char*,bool);
bool muse_settings_set_openai_model(const char*);
void muse_settings_set_chat_provider(int);
void muse_settings_set_tts_provider(int);
void muse_settings_set_speaker_on(bool);
void muse_settings_set_volume(int);
void muse_settings_set_brightness(int);
void muse_settings_set_sleep_s(int);
void muse_wakeword_set_enabled(bool);
void muse_settings_set_hatch_host(const char*);
void muse_settings_set_hatch_vm(const char*);
void muse_settings_set_wifi_on(bool);
void muse_settings_set_wifi(const char*,const char*);
void mbedtls_platform_zeroize(void*,size_t);
'''
HARNESS=r'''
#include <assert.h>
#include <stdlib.h>
#include "muse_usb_setup.h"
static int changes,wipes;static bool save_ok=true;static char ssid[33],pass[65];
void muse_wifi_status(muse_wifi_status_t *s){memset(s,0,sizeof(*s));s->state=3;strcpy(s->ssid,"my-wifi");}
void muse_settings_openai_model(char*s,size_t n){snprintf(s,n,"gpt-4.1-mini");}
void muse_settings_hatch_host(char*s){strcpy(s,"example.com");}
void muse_settings_hatch_vm(char*s){strcpy(s,"vm-1");}
bool muse_link_hatch_linked(void){return true;}
bool muse_link_sdk_token_changed(void){return false;}
const char*muse_link_sdk_token(void){return "never-return-this-token";}
size_t muse_settings_hatch_token_len(void){return 20;}
bool muse_settings_gemini_configured(void){return true;}
bool muse_settings_set_gemini_key(const char*s){assert(!strcmp(s,"gemini-test"));changes++;return save_ok;}
bool muse_settings_glm_configured(void){return true;}
bool muse_settings_qwen_configured(void){return true;}
bool muse_settings_set_glm_key(const char*s){(void)s;changes++;return save_ok;}
bool muse_settings_set_qwen_key(const char*s){(void)s;changes++;return save_ok;}
void muse_settings_qwen_workspace(char*s,size_t n){snprintf(s,n,"llm-test");}
void muse_settings_qwen_model(char*s,size_t n){snprintf(s,n,"qwen-plus");}
int muse_settings_qwen_region(void){return 0;}
bool muse_settings_set_qwen_workspace(const char*s){(void)s;changes++;return save_ok;}
bool muse_settings_set_qwen_model(const char*s){(void)s;changes++;return save_ok;}
void muse_settings_set_qwen_region(int n){(void)n;changes++;}
bool muse_settings_deepseek_configured(void){return true;}
bool muse_settings_claude_configured(void){return true;}
bool muse_settings_openai_configured(void){return true;}
bool muse_settings_google_tts_configured(void){return true;}
int muse_settings_chat_provider(void){return 1;}
int muse_settings_tts_provider(void){return 0;}
bool muse_settings_speaker_on(void){return true;}
int muse_settings_volume(void){return 50;}
int muse_settings_brightness(void){return 80;}
int muse_settings_sleep_s(void){return 0;}
bool muse_wakeword_enabled(void){return true;}
bool muse_wifi_scanning(void){return false;}
int muse_wifi_scan_results(muse_wifi_ap_t*a,int n,uint32_t*g){(void)a;(void)n;*g=0;return 0;}
int muse_wifi_scan(void){return ESP_OK;}
void muse_hatch_status(muse_hatch_status_t*h){memset(h,0,sizeof(*h));h->state=4;}
void muse_hatch_test(void){changes++;}
bool muse_voice_camera(void){return true;}
int muse_settings_visual_scene(void){return 0;}
void muse_settings_set_visual_scene(int n){(void)n;}
void muse_openai_chat_status(char*s,size_t n){snprintf(s,n,"Ready");}
bool muse_settings_set_deepseek_key(const char*s){assert(!strcmp(s,"test-deepseek"));changes++;return save_ok;}
bool muse_settings_set_claude_key(const char*s){assert(!strcmp(s,"test-claude"));changes++;return save_ok;}
bool muse_settings_set_openai_key(const char*s){assert(!strcmp(s,"test-openai"));changes++;return save_ok;}
bool muse_settings_set_google_tts_key(const char*s){(void)s;changes++;return true;}
esp_err_t muse_settings_set_hatch_token(const char*s,bool b){(void)s;assert(!b);changes++;return ESP_OK;}
bool muse_settings_set_openai_model(const char*s){(void)s;changes++;return true;}
void muse_settings_set_chat_provider(int i){(void)i;changes++;}
void muse_settings_set_tts_provider(int i){(void)i;changes++;}
void muse_settings_set_speaker_on(bool b){(void)b;changes++;}
void muse_settings_set_volume(int i){(void)i;changes++;}
void muse_settings_set_brightness(int i){(void)i;changes++;}
void muse_settings_set_sleep_s(int i){(void)i;changes++;}
void muse_wakeword_set_enabled(bool b){(void)b;changes++;}
void muse_settings_set_hatch_host(const char*s){(void)s;changes++;}
void muse_settings_set_hatch_vm(const char*s){(void)s;changes++;}
void muse_settings_set_wifi_on(bool b){assert(b);changes++;}
void muse_settings_set_wifi(const char*s,const char*p){snprintf(ssid,sizeof(ssid),"%s",s);snprintf(pass,sizeof(pass),"%s",p);changes++;}
void mbedtls_platform_zeroize(void*p,size_t n){memset(p,0,n);wipes++;}
static int call(const char*json,uint8_t*out,size_t cap,size_t*len){esp_iris_rpc_request_t r={(const uint8_t*)json,strlen(json)};return muse_usb_setup_rpc(&r,out,cap,len,NULL);}
int main(void){
 uint8_t out[4000];size_t n;
 assert(call("{\"op\":\"status\"}",out,sizeof(out)-1,&n)==ESP_OK);out[n]=0;
 assert(strstr((char*)out,"setup_version") && !strstr((char*)out,"never-return-this-token") && !changes);
 const char*bad[]={"{}","{\"op\":\"wipe\"}","{\"op\":\"set\",\"volume\":101}","{\"op\":\"set\",\"volume\":5,\"volume\":6}","{\"op\":\"set\",\"ssid\":\"x\"}","{\"op\":\"set\",\"password\":\"12345678\"}","{\"op\":\"set\",\"ssid\":\"\",\"password\":\"\"}","{\"op\":\"set\",\"device_token\":\"mgst_invalid\"}","{\"op\":\"set\",\"model\":\"bad model\"}","{\"op\":\"set\",\"openai_key\":\"abc\\u0000hidden\"}","{\"op\":\"set\",\"tts_provider\":3}","{\"op\":\"set\",\"speaker\":1}","{\"op\":\"set\",\"unknown\":true}","{\"op\":\"set\"} trailing"};
 for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++){assert(call(bad[i],out,sizeof(out),&n)==ESP_ERR_INVALID_ARG);assert(!changes);}
 assert(call("{\"op\":\"set\",\"ssid\":\"日本語SSID\",\"password\":\"12345678\",\"model\":\"gpt-4.1-mini\",\"chat_provider\":1,\"tts_provider\":0,\"openai_key\":\"test-openai\"}",out,sizeof(out)-1,&n)==ESP_OK);out[n]=0;
 assert(!strcmp(ssid,"日本語SSID") && !strcmp(pass,"12345678") && changes==6 && strstr((char*)out,"true"));
 assert(!strstr((char*)out,"test-openai") && wipes>5);
 int before_qwen=changes;
 assert(call("{\"op\":\"set\",\"qwen_region\":5}",out,sizeof(out),&n)==ESP_ERR_INVALID_ARG);
 assert(call("{\"op\":\"set\",\"qwen_workspace\":\"test.example\"}",out,sizeof(out),&n)==ESP_ERR_INVALID_ARG);
 assert(changes==before_qwen);
 assert(call("{\"op\":\"set\",\"qwen_region\":0,\"qwen_workspace\":\"llm-test\",\"qwen_model\":\"qwen-plus\",\"qwen_key\":\"fake-key\"}",out,sizeof(out)-1,&n)==ESP_OK);
 out[n]=0;assert(strstr((char*)out,"true") && !strstr((char*)out,"fake-key") && changes==before_qwen+4);
 assert(call("{\"op\":\"set\",\"gemini_key\":\"gemini-test\"}",out,sizeof(out)-1,&n)==ESP_OK);
 out[n]=0;assert(strstr((char*)out,"true") && !strstr((char*)out,"gemini-test"));
 save_ok=false;assert(call("{\"op\":\"set\",\"openai_key\":\"test-openai\"}",out,sizeof(out)-1,&n)==ESP_OK);out[n]=0;assert(strstr((char*)out,"false"));
 return 0;
}
'''
class USBSetupTest(unittest.TestCase):
 def test_validation_secret_redaction_and_writes(self):
  with tempfile.TemporaryDirectory() as tmp:
   d=Path(tmp);(d/'fakes.h').write_text(FAKES)
   for name in ['esp_iris.h','muse_settings.h','muse_wifi.h','muse_link.h','muse_chat.h','muse_voice.h','muse_openai_chat.h','muse_wakeword_glue.h','mbedtls/platform_util.h']:
    p=d/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('#include "fakes.h"\n')
   (d/'h.c').write_text(HARNESS);component=ROOT/'components_mosaico/muse_mosaico_iris';cjson=ROOT/'managed_components/espressif__cjson/cJSON'
   build=subprocess.run(['cc','-std=gnu11','-Wall','-Wextra','-Werror','-Wno-deprecated-declarations','-fsanitize=address,undefined','-I'+str(d),'-I'+str(component),'-I'+str(cjson),str(d/'h.c'),str(component/'muse_usb_setup.c'),str(cjson/'cJSON.c'),'-lm','-o',str(d/'run')],capture_output=True,text=True)
   self.assertEqual(build.returncode,0,build.stderr)
   test=subprocess.run([str(d/'run')],capture_output=True,text=True,timeout=10);self.assertEqual(test.returncode,0,test.stderr)
 def test_rpc_budget_includes_recovery_services(self):
  config=(ROOT/'devices/sdkconfig.muse-esp-mosaico-iris').read_text();self.assertIn('CONFIG_ESP_IRIS_MAX_RPC_HANDLERS=16',config)
  source=(ROOT/'components_mosaico/muse_mosaico_iris/muse_mosaico_iris.c').read_text();self.assertIn('CONFIG_ESP_IRIS_MAX_RPC_HANDLERS < 11',source)
