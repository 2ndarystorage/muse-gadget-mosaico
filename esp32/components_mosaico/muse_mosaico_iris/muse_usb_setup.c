#include "muse_usb_setup.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "mbedtls/platform_util.h"
#include "muse_settings.h"
#include "muse_wifi.h"
#include "muse_link.h"
#include "muse_chat.h"
#include "muse_voice.h"
#include "muse_openai_chat.h"
#if CONFIG_MUSE_MOSAICO_CAMERA
#include "muse_photo_album.h"
#endif
#include "muse_wakeword_glue.h"

static bool plain(const cJSON *j,size_t max,bool empty)
{
    if(!cJSON_IsString(j) || strlen(j->valuestring)>max || (!empty && !j->valuestring[0]))return false;
    for(const unsigned char *p=(void*)j->valuestring;*p;p++)if(*p<0x21 || *p>0x7e)return false;
    return true;
}
static bool number(const cJSON *j,int min,int max)
{
    return cJSON_IsNumber(j) && isfinite(j->valuedouble) && j->valuedouble==j->valueint && j->valueint>=min && j->valueint<=max;
}
static bool clean_text(const cJSON *j,size_t max,bool empty)
{
    if(!cJSON_IsString(j) || strlen(j->valuestring)>max || (!empty && !j->valuestring[0]))return false;
    for(const unsigned char *p=(void*)j->valuestring;*p;p++)if(*p<0x20 || *p==0x7f)return false;
    return true;
}
static bool known(const char *key)
{
    static const char *names[]={"op","visual_scene","ssid","password","chat_provider","tts_provider","model","speaker","volume","brightness","sleep","wake_word","openai_key","claude_key","deepseek_key","glm_key","gemini_key","qwen_key","qwen_region","qwen_workspace","qwen_model","google_key","device_token","muse_server","vm_id"};
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(!strcmp(key,names[i]))return true;
    return false;
}
static void wipe_json(cJSON *j)
{
    for(cJSON *item=j?j->child:NULL;item;item=item->next)
        if(cJSON_IsString(item) && item->valuestring)mbedtls_platform_zeroize(item->valuestring,strlen(item->valuestring));
    cJSON_Delete(j);
}
static cJSON *status(void)
{
    cJSON *out=cJSON_CreateObject();if(!out)return NULL;
    muse_wifi_status_t w;muse_wifi_status(&w);
    char model[64],host[MUSE_HOST_MAX+1],vm[MUSE_VM_MAX+1];
    muse_settings_openai_model(model,sizeof(model));muse_settings_hatch_host(host);muse_settings_hatch_vm(vm);
    cJSON_AddNumberToObject(out,"setup_version",1);
    cJSON_AddNumberToObject(out,"visual_scene",muse_settings_visual_scene());
#if CONFIG_MUSE_MOSAICO_CAMERA
    cJSON_AddBoolToObject(out,"camera_enabled",true);
    cJSON_AddNumberToObject(out,"photo_count",muse_photo_album_count());
    cJSON_AddBoolToObject(out,"photo_saved",muse_photo_album_saved());
    cJSON_AddBoolToObject(out,"photo_visible",muse_photo_album_visible());
#else
    cJSON_AddBoolToObject(out,"camera_enabled",false);
#endif
    char ai_status[96];muse_openai_chat_status(ai_status,sizeof(ai_status));
    cJSON_AddStringToObject(out,"ai_status",ai_status);
    cJSON_AddNumberToObject(out,"wifi_state",w.state);
    cJSON_AddStringToObject(out,"ssid",w.ssid);cJSON_AddStringToObject(out,"ip",w.ip);
    cJSON_AddStringToObject(out,"wifi_detail",w.detail);
    muse_hatch_status_t h;muse_hatch_status(&h);
    cJSON_AddNumberToObject(out,"muse_state",h.state);
    cJSON_AddStringToObject(out,"muse_detail",h.detail);
    cJSON_AddBoolToObject(out,"paired",muse_link_hatch_linked());
    cJSON_AddBoolToObject(out,"sdk_changed",muse_link_sdk_token_changed());
    cJSON_AddBoolToObject(out,"muse_configured",muse_link_sdk_token()!=NULL);
    cJSON_AddBoolToObject(out,"device_configured",muse_settings_hatch_token_len()>0);
    char workspace[64], qwen_model[64];
    muse_settings_qwen_workspace(workspace, sizeof(workspace));
    muse_settings_qwen_model(qwen_model, sizeof(qwen_model));
    cJSON_AddBoolToObject(out,"gemini_configured",muse_settings_gemini_configured());
    cJSON_AddBoolToObject(out,"glm_configured",muse_settings_glm_configured());
    cJSON_AddBoolToObject(out,"qwen_configured",muse_settings_qwen_configured());
    cJSON_AddNumberToObject(out,"qwen_region",muse_settings_qwen_region());
    cJSON_AddStringToObject(out,"qwen_workspace",workspace);
    cJSON_AddStringToObject(out,"qwen_model",qwen_model);
    cJSON_AddBoolToObject(out,"deepseek_configured",muse_settings_deepseek_configured());
    cJSON_AddBoolToObject(out,"claude_configured",muse_settings_claude_configured());
    cJSON_AddBoolToObject(out,"openai_configured",muse_settings_openai_configured());
    cJSON_AddBoolToObject(out,"google_configured",muse_settings_google_tts_configured());
    cJSON_AddNumberToObject(out,"chat_provider",muse_settings_chat_provider());
    cJSON_AddNumberToObject(out,"tts_provider",muse_settings_tts_provider());
    cJSON_AddStringToObject(out,"model",model);cJSON_AddStringToObject(out,"muse_server",host);cJSON_AddStringToObject(out,"vm_id",vm);
    cJSON_AddBoolToObject(out,"speaker",muse_settings_speaker_on());
    cJSON_AddNumberToObject(out,"volume",muse_settings_volume());
    cJSON_AddNumberToObject(out,"brightness",muse_settings_brightness());
    cJSON_AddNumberToObject(out,"sleep",muse_settings_sleep_s());
    cJSON_AddBoolToObject(out,"wake_word",muse_wakeword_enabled());
    cJSON_AddBoolToObject(out,"scanning",muse_wifi_scanning());
    cJSON *aps=cJSON_AddArrayToObject(out,"networks");
    muse_wifi_ap_t found[8];uint32_t generation;int n=muse_wifi_scan_results(found,8,&generation);
    for(int i=0;aps && i<n;i++) {
        cJSON *ap=cJSON_CreateObject();if(!ap)continue;
        cJSON_AddStringToObject(ap,"ssid",found[i].ssid);cJSON_AddNumberToObject(ap,"rssi",found[i].rssi);
        cJSON_AddBoolToObject(ap,"secure",found[i].secure);cJSON_AddItemToArray(aps,ap);
    }
    return out;
}
static bool validate(cJSON *root)
{
    for(cJSON *j=root->child;j;j=j->next) {
        if(!j->string || !known(j->string))return false;
        for(cJSON *k=j->next;k;k=k->next)if(k->string && !strcmp(j->string,k->string))return false;
        const char *name=j->string;
        if(!strcmp(name,"op"))continue;
        if(!strcmp(name,"ssid")) {if(!clean_text(j,MUSE_SSID_MAX,false))return false;}
        else if(!strcmp(name,"password")) {
            if(!clean_text(j,MUSE_PASS_MAX,true))return false;
            size_t n=strlen(j->valuestring);
            if(n && n<8)return false;
            if(n==64)for(const char *p=j->valuestring;*p;p++)if(!isxdigit((unsigned char)*p))return false;
        }
        else if(!strcmp(name,"visual_scene")) {if(!number(j,0,4))return false;}
        else if(!strcmp(name,"chat_provider")) {if(!number(j,0,1))return false;}
        else if(!strcmp(name,"tts_provider")) {if(!number(j,0,2))return false;}
        else if(!strcmp(name,"volume") || !strcmp(name,"brightness")) {if(!number(j,!strcmp(name,"brightness")?10:0,100))return false;}
        else if(!strcmp(name,"sleep")) {if(!number(j,0,86400))return false;}
        else if(!strcmp(name,"speaker") || !strcmp(name,"wake_word")) {if(!cJSON_IsBool(j))return false;}
        else if(!strcmp(name,"model") || !strcmp(name,"qwen_model")) {
            if(!plain(j,63,false))return false;
            for(const char *p=j->valuestring;*p;p++)if(!isalnum((unsigned char)*p) && !strchr("._-",*p))return false;
        }
        else if(!strcmp(name,"openai_key") || !strcmp(name,"claude_key") || !strcmp(name,"deepseek_key") || !strcmp(name,"glm_key") || !strcmp(name,"gemini_key") || !strcmp(name,"qwen_key")) {if(!plain(j,511,false))return false;}
        else if(!strcmp(name,"qwen_region")) {if(!number(j,0,MUSE_QWEN_REGION_COUNT-1))return false;}
        else if(!strcmp(name,"qwen_workspace")) {
            if(!plain(j,63,false))return false;
            const char *id=j->valuestring;
            if(id[0]=='-' || id[strlen(id)-1]=='-')return false;
            for(const char *p=id;*p;p++)if(!(*p>='a' && *p<='z') && !(*p>='0' && *p<='9') && *p!='-')return false;
        }
        else if(!strcmp(name,"google_key")) {if(!plain(j,255,false))return false;}
        else if(!strcmp(name,"device_token")) {
            if(!plain(j,MUSE_TOKEN_MAX,false) || !strncmp(j->valuestring,"mgst_",5))return false;
        }
        else if(!strcmp(name,"muse_server")) {
            if(!plain(j,MUSE_HOST_MAX,true))return false;
            for(const char *p=j->valuestring;*p;p++)if(!isalnum((unsigned char)*p) && !strchr(".-:[]",*p))return false;
        }
        else if(!strcmp(name,"vm_id")) {if(!plain(j,MUSE_VM_MAX,true))return false;}
    }
    cJSON *ssid=cJSON_GetObjectItemCaseSensitive(root,"ssid"),*password=cJSON_GetObjectItemCaseSensitive(root,"password");
    return (!ssid && !password) || (ssid && password);
}
static bool apply(cJSON *root)
{
    cJSON *j;bool ok=true;
#define FIELD(name) ((j=cJSON_GetObjectItemCaseSensitive(root,name))!=NULL)
    if(FIELD("gemini_key"))ok=muse_settings_set_gemini_key(j->valuestring)&&ok;
    if(FIELD("glm_key"))ok=muse_settings_set_glm_key(j->valuestring)&&ok;
    if(FIELD("qwen_workspace"))ok=muse_settings_set_qwen_workspace(j->valuestring)&&ok;
    if(FIELD("qwen_model"))ok=muse_settings_set_qwen_model(j->valuestring)&&ok;
    if(ok && FIELD("qwen_key"))ok=muse_settings_set_qwen_key(j->valuestring);
    if(ok && FIELD("qwen_region"))muse_settings_set_qwen_region(j->valueint);
    if(FIELD("deepseek_key"))ok=muse_settings_set_deepseek_key(j->valuestring)&&ok;
    if(FIELD("claude_key"))ok=muse_settings_set_claude_key(j->valuestring)&&ok;
    if(FIELD("openai_key"))ok=muse_settings_set_openai_key(j->valuestring)&&ok;
    if(FIELD("google_key"))ok=muse_settings_set_google_tts_key(j->valuestring)&&ok;
    if(FIELD("device_token"))ok=(muse_settings_set_hatch_token(j->valuestring,false)==ESP_OK)&&ok;
    if(FIELD("model"))ok=muse_settings_set_openai_model(j->valuestring)&&ok;
    if(FIELD("visual_scene"))muse_settings_set_visual_scene(j->valueint);
    if(FIELD("chat_provider"))muse_settings_set_chat_provider(j->valueint);
    if(FIELD("tts_provider"))muse_settings_set_tts_provider(j->valueint);
    if(FIELD("speaker"))muse_settings_set_speaker_on(cJSON_IsTrue(j));
    if(FIELD("volume"))muse_settings_set_volume(j->valueint);
    if(FIELD("brightness"))muse_settings_set_brightness(j->valueint);
    if(FIELD("sleep"))muse_settings_set_sleep_s(j->valueint);
    if(FIELD("wake_word"))muse_wakeword_set_enabled(cJSON_IsTrue(j));
    if(FIELD("muse_server"))muse_settings_set_hatch_host(j->valuestring);
    if(FIELD("vm_id"))muse_settings_set_hatch_vm(j->valuestring);
    if(FIELD("ssid")) {
        const char *ssid=j->valuestring;const char *password=cJSON_GetObjectItemCaseSensitive(root,"password")->valuestring;
        muse_settings_set_wifi_on(true);muse_settings_set_wifi(ssid,password);
    }
#undef FIELD
    return ok;
}
esp_err_t muse_usb_setup_rpc(const esp_iris_rpc_request_t *request,uint8_t *response,
                            size_t capacity,size_t *size,void *ctx)
{
    (void)ctx;*size=0;
    if(!request->payload || !request->payload_size || request->payload_size>3500 || capacity<32)return ESP_ERR_INVALID_ARG;
    /* Reject trailing bytes and embedded NUL; credentials cannot hide a suffix. */
    if(memchr(request->payload,0,request->payload_size))return ESP_ERR_INVALID_ARG;
    char *payload=malloc(request->payload_size+1);if(!payload)return ESP_ERR_NO_MEM;
    memcpy(payload,request->payload,request->payload_size);payload[request->payload_size]=0;
    if(strstr(payload,"\\u0000")) {mbedtls_platform_zeroize(payload,request->payload_size);free(payload);return ESP_ERR_INVALID_ARG;}
    const char *end=NULL;cJSON *root=cJSON_ParseWithOpts(payload,&end,true);
    mbedtls_platform_zeroize(payload,request->payload_size);free(payload);
    if(!cJSON_IsObject(root)) {wipe_json(root);return ESP_ERR_INVALID_ARG;}
    cJSON *op=cJSON_GetObjectItemCaseSensitive(root,"op");cJSON *out=NULL;esp_err_t err=ESP_OK;
    if(!cJSON_IsString(op))err=ESP_ERR_INVALID_ARG;
    else if(!strcmp(op->valuestring,"status"))out=status();
    else if(!strcmp(op->valuestring,"scan")) {
        esp_err_t scan=muse_wifi_scan();out=cJSON_CreateObject();
        cJSON_AddBoolToObject(out,"accepted",scan==ESP_OK || muse_wifi_scanning());
    }
#if CONFIG_MUSE_MOSAICO_CAMERA
    else if(!strcmp(op->valuestring,"gallery") || !strcmp(op->valuestring,"gallery_close")) {
        if(!strcmp(op->valuestring,"gallery"))muse_photo_album_open();else muse_photo_album_close();
        out=cJSON_CreateObject();cJSON_AddBoolToObject(out,"accepted",true);
    }
#endif
    else if(!strcmp(op->valuestring,"camera")) {out=cJSON_CreateObject();cJSON_AddBoolToObject(out,"accepted",muse_voice_camera());}
    else if(!strcmp(op->valuestring,"test")) {muse_hatch_test();out=cJSON_CreateObject();cJSON_AddBoolToObject(out,"accepted",true);}
    else if(!strcmp(op->valuestring,"set")) {
        if(!validate(root))err=ESP_ERR_INVALID_ARG;
        else {bool ok=apply(root);out=cJSON_CreateObject();cJSON_AddBoolToObject(out,"saved",ok);}
    }
    else err=ESP_ERR_INVALID_ARG;
    wipe_json(root);
    if(err!=ESP_OK) {cJSON_Delete(out);return err;}
    char *json=out?cJSON_PrintUnformatted(out):NULL;cJSON_Delete(out);
    if(!json)return ESP_ERR_NO_MEM;
    size_t n=strlen(json);if(n>capacity) {free(json);return ESP_ERR_NO_MEM;}
    memcpy(response,json,n);*size=n;free(json);return ESP_OK;
}
