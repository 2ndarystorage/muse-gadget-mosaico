#include "muse_news.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define FEED_LIMIT (192 * 1024)
static void utf8_copy(char *dst, size_t cap, const char *src, size_t length)
{
    if (!cap) return;
    size_t n=length < cap-1 ? length : cap-1;
    while (n && n<length && ((unsigned char)src[n]&0xc0)==0x80) n--;
    memcpy(dst,src,n);dst[n]=0;
}
/* Bounded RSS fields: exclude channel title, tolerate CDATA, decode entities. */
static void field(const char *begin, const char *end, const char *name, char *out, size_t cap)
{
    char tag[32];snprintf(tag,sizeof(tag),"<%s>",name);
    const char *p=strstr(begin,tag);out[0]=0;
    if (!p || p>=end) return;
    p+=strlen(tag);snprintf(tag,sizeof(tag),"</%s>",name);
    const char *q=strstr(p,tag);if(!q || q>end) return;
    if(q-p>=12 && !strncmp(p,"<![CDATA[",9) && !strncmp(q-3,"]]>",3)) {p+=9;q-=3;}
    size_t used=0;
    while(p<q && used+1<cap) {
        if(*p=='<') {const char *close=memchr(p,'>',q-p);if(!close) break;p=close+1;continue;}
        if(*p=='&') {
            static const struct {const char *entity,*text;} entities[]={
                {"&amp;","&"},{"&lt;","＜"},{"&gt;","＞"},{"&quot;","\""},{"&apos;","'"},{"&#39;","'"},{"&nbsp;"," "}};
            bool found=false;
            for(unsigned i=0;i<sizeof(entities)/sizeof(entities[0]);i++) {
                size_t n=strlen(entities[i].entity),k=strlen(entities[i].text);
                if((size_t)(q-p)>=n && !strncmp(p,entities[i].entity,n)) {
                    if(used+k>=cap) goto done;
                    memcpy(out+used,entities[i].text,k);used+=k;p+=n;found=true;break;
                }
            }
            if(found)continue;
        }
        unsigned char c=(unsigned char)*p;
        size_t n=c<0x80?1:(c&0xe0)==0xc0?2:(c&0xf0)==0xe0?3:(c&0xf8)==0xf0?4:1;
        if(p+n>q || used+n>=cap)break;
        if(n==1 && isspace(c)) {if(used && out[used-1]!=' ')out[used++]=' ';p++;}
        else {memcpy(out+used,p,n);used+=n;p+=n;}
    }
done:
    while(used && out[used-1]==' ')used--;
    out[used]=0;
}
bool muse_news_parse(const char *xml, muse_news_result_t *result)
{
    memset(result,0,sizeof(*result));
    if(!xml) return false;
    const char *p=xml;
    while(result->count<MUSE_NEWS_COUNT && (p=strstr(p,"<item>"))) {
        const char *end=strstr(p,"</item>");if(!end)break;
        muse_news_item_t *item=&result->items[result->count];
        field(p,end,"title",item->title,sizeof(item->title));
        field(p,end,"link",item->link,sizeof(item->link));
        field(p,end,"pubDate",item->published,sizeof(item->published));
        if(item->title[0] && !strncmp(item->link,"https://",8)) {
            bool duplicate=false;
            for(int i=0;i<result->count;i++)if(!strcmp(result->items[i].link,item->link))duplicate=true;
            if(!duplicate)result->count++;
        }
        p=end+7;
    }
    if(!result->count)snprintf(result->error,sizeof(result->error),"ニュース見出しを取得できませんでした");
    return result->count>0;
}
bool muse_news_fetch(muse_news_result_t *result)
{
    memset(result,0,sizeof(*result));
    bool ok=false;
    esp_http_client_config_t cfg={.url=MUSE_NEWS_FEED,.crt_bundle_attach=esp_crt_bundle_attach,
        .timeout_ms=15000,.buffer_size=4096,.buffer_size_tx=1024};
    esp_http_client_handle_t client=esp_http_client_init(&cfg);
    char *xml=NULL;
    if(!client)goto done;
    if(esp_http_client_open(client,0)!=ESP_OK)goto done;
    int64_t expected=esp_http_client_fetch_headers(client);
    if(esp_http_client_get_status_code(client)!=200 || expected<0 || expected>FEED_LIMIT)goto done;
    xml=heap_caps_malloc(FEED_LIMIT+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!xml)goto done;
    size_t used=0;
    while(used<FEED_LIMIT) {
        int n=esp_http_client_read(client,xml+used,FEED_LIMIT-used);
        if(n<=0)break;
        used+=n;
    }
    xml[used]=0;
    if(used==FEED_LIMIT || !esp_http_client_is_complete_data_received(client))goto done;
    ok=muse_news_parse(xml,result);
done:
    if(client) {esp_http_client_close(client);esp_http_client_cleanup(client);}
    free(xml);
    if(!ok && !result->error[0])snprintf(result->error,sizeof(result->error),"ニュース取得失敗。Wi-Fiを確認してください");
    return ok;
}
static SemaphoreHandle_t s_lock;
static QueueHandle_t s_jobs;
static unsigned s_generation;
static bool s_ready,s_failed;
static char s_text[MUSE_NEWS_TEXT_MAX];
static void news_task(void *arg)
{
    (void)arg;unsigned gen;
    for(;;) {
        if(xQueueReceive(s_jobs,&gen,portMAX_DELAY)!=pdTRUE)continue;
        muse_news_result_t *r=heap_caps_calloc(1,sizeof(*r),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        bool ok=r && muse_news_fetch(r);
        char text[MUSE_NEWS_TEXT_MAX]="NHKの最新ニュース見出しです。\n";
        if(ok) {
            size_t used=strlen(text);
            for(int i=0;i<r->count;i++) {
                int n=snprintf(text+used,sizeof(text)-used,"%d件目。%s。\n",i+1,r->items[i].title);
                if(n<0 || (size_t)n>=sizeof(text)-used)break;
                used+=n;
            }
        } else snprintf(text,sizeof(text),"%s",r?r->error:"ニュース用メモリ不足");
        free(r);
        xSemaphoreTake(s_lock,portMAX_DELAY);
        if(gen==s_generation) {utf8_copy(s_text,sizeof(s_text),text,strlen(text));s_failed=!ok;s_ready=true;}
        xSemaphoreGive(s_lock);
    }
}
void muse_news_init(void)
{
    if(s_lock)return;
    s_lock=xSemaphoreCreateMutex();s_jobs=xQueueCreate(1,sizeof(unsigned));
    if(!s_lock || !s_jobs || xTaskCreatePinnedToCoreWithCaps(news_task,"news",8192,NULL,3,NULL,0,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)!=pdPASS) {
        if(s_jobs)vQueueDelete(s_jobs);
        if(s_lock)vSemaphoreDelete(s_lock);
        s_jobs=NULL;s_lock=NULL;
    }
}
void muse_news_cancel(void)
{
    if(!s_lock)return;
    xSemaphoreTake(s_lock,portMAX_DELAY);s_generation++;s_ready=false;xSemaphoreGive(s_lock);
    unsigned ignored;xQueueReceive(s_jobs,&ignored,0);
}
bool muse_news_start(void)
{
    if(!s_lock)return false;
    muse_news_cancel();xSemaphoreTake(s_lock,portMAX_DELAY);unsigned gen=s_generation;xSemaphoreGive(s_lock);
    return xQueueSend(s_jobs,&gen,0)==pdTRUE;
}
bool muse_news_read(char *text,size_t cap,bool *failed)
{
    if(!s_lock)return false;
    xSemaphoreTake(s_lock,portMAX_DELAY);bool ready=s_ready;
    if(ready) {utf8_copy(text,cap,s_text,strlen(s_text));*failed=s_failed;s_ready=false;}
    xSemaphoreGive(s_lock);return ready;
}
