#include "muse_news.h"
#include "muse_settings.h"
#include <stdatomic.h>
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
static bool fetch_feed(const char *url,muse_news_result_t *result,bool weather);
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
bool muse_news_fetch(muse_news_result_t *result){return fetch_feed(MUSE_NEWS_FEED,result,false);}
static bool fetch_feed(const char *url,muse_news_result_t *result,bool weather)
{
    memset(result,0,sizeof(*result));
    bool ok=false;
    esp_http_client_config_t cfg={.url=url,.crt_bundle_attach=esp_crt_bundle_attach,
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
    ok=weather?muse_news_weather_parse(xml,result):muse_news_parse(xml,result);
done:
    if(client) {esp_http_client_close(client);esp_http_client_cleanup(client);}
    free(xml);
    if(!ok && !result->error[0])snprintf(result->error,sizeof(result->error),"ニュース取得失敗。Wi-Fiを確認してください");
    return ok;
}
static atomic_int next_category;
void muse_news_select(int category){if(category>=0 && category<MUSE_NEWS_CATEGORY_COUNT)atomic_store(&next_category,category);}
static const char *regions[]={"川崎市","京都市","東京都","大阪市"};
const char *muse_news_region_name(int region){return regions[region>=0 && region<4?region:0];}
static const char *local_queries[]={"%E5%B7%9D%E5%B4%8E%E5%B8%82","%E4%BA%AC%E9%83%BD%E5%B8%82","%E6%9D%B1%E4%BA%AC%E9%83%BD","%E5%A4%A7%E9%98%AA%E5%B8%82"};
static const char *weather_codes[]={"140000","260000","130000","270000"};
static const char *feeds[]={MUSE_NEWS_FEED,"https://rss.itmedia.co.jp/rss/2.0/aiplus.xml",
 "https://news.yahoo.co.jp/rss/topics/entertainment.xml","https://news.web.nhk/n-data/conf/na/rss/cat5.xml",
 NULL,"https://news.google.com/rss/search?q=%E4%BA%AC%E9%83%BD%E3%82%B5%E3%83%B3%E3%82%AC%20when%3A14d&hl=ja&gl=JP&ceid=JP%3Aja",NULL,
 "https://news.web.nhk/n-data/conf/na/rss/cat7.xml","https://news.web.nhk/n-data/conf/na/rss/cat3.xml","https://news.web.nhk/n-data/conf/na/rss/cat6.xml"};
static const char *intros[]={"NHKのニュース速報の見出しです。","ITmedia AIニュースの見出しです。","Yahoo!ニュースの芸能見出しです。","NHKの経済ニュースの見出しです。",
 "Googleニュースの地方ニュース見出しです。","Googleニュースの京都サンガの見出しです。","気象庁の天気予報です。","NHKのスポーツニュースの見出しです。","NHKの科学・文化ニュースの見出しです。","NHKの国際ニュースの見出しです。"};
typedef struct {unsigned generation;int category,region,count;} news_job_t;
static SemaphoreHandle_t s_lock;
static QueueHandle_t s_jobs;
static unsigned s_generation;
static bool s_ready,s_failed;
static char s_text[MUSE_NEWS_TEXT_MAX];
static void news_task(void *arg)
{
    (void)arg;news_job_t job;
    for(;;) {
        if(xQueueReceive(s_jobs,&job,portMAX_DELAY)!=pdTRUE)continue;
        muse_news_result_t *r=heap_caps_calloc(1,sizeof(*r),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        char url[384];const char *feed=feeds[job.category];
        if(job.category==MUSE_NEWS_LOCAL){snprintf(url,sizeof(url),"https://news.google.com/rss/search?q=%s%%20when%%3A7d&hl=ja&gl=JP&ceid=JP%%3Aja",local_queries[job.region]);feed=url;}
        if(job.category==MUSE_NEWS_WEATHER){snprintf(url,sizeof(url),"https://www.jma.go.jp/bosai/forecast/data/forecast/%s.json",weather_codes[job.region]);feed=url;}
        bool ok=r && fetch_feed(feed,r,job.category==MUSE_NEWS_WEATHER);
        char text[MUSE_NEWS_TEXT_MAX];snprintf(text,sizeof(text),"%s%s\n",job.category==MUSE_NEWS_LOCAL || job.category==MUSE_NEWS_WEATHER?regions[job.region]:"",intros[job.category]);
        if(ok) {
            size_t used=strlen(text);
            for(int i=0;i<r->count && (job.category==MUSE_NEWS_WEATHER || i<job.count);i++) {
                int n=snprintf(text+used,sizeof(text)-used,"%d件目。%s。\n",i+1,r->items[i].title);
                if(n<0 || (size_t)n>=sizeof(text)-used)break;
                used+=n;
            }
        } else snprintf(text,sizeof(text),"%s",r?r->error:"ニュース用メモリ不足");
        free(r);
        xSemaphoreTake(s_lock,portMAX_DELAY);
        if(job.generation==s_generation) {utf8_copy(s_text,sizeof(s_text),text,strlen(text));s_failed=!ok;s_ready=true;}
        xSemaphoreGive(s_lock);
    }
}
void muse_news_init(void)
{
    if(s_lock)return;
    s_lock=xSemaphoreCreateMutex();s_jobs=xQueueCreate(1,sizeof(news_job_t));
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
    news_job_t ignored;xQueueReceive(s_jobs,&ignored,0);
}
bool muse_news_start(void)
{
    if(!s_lock)return false;
    muse_news_cancel();xSemaphoreTake(s_lock,portMAX_DELAY);news_job_t job={.generation=s_generation,.category=atomic_load(&next_category),.region=muse_settings_news_region(),.count=muse_settings_news_count()};
    if(job.region<0 || job.region>3)job.region=0;
    if(job.count<1 || job.count>3)job.count=3;
    xSemaphoreGive(s_lock);
    return xQueueSend(s_jobs,&job,0)==pdTRUE;
}
bool muse_news_read(char *text,size_t cap,bool *failed)
{
    if(!s_lock)return false;
    xSemaphoreTake(s_lock,portMAX_DELAY);bool ready=s_ready;
    if(ready) {utf8_copy(text,cap,s_text,strlen(s_text));*failed=s_failed;s_ready=false;}
    xSemaphoreGive(s_lock);return ready;
}
