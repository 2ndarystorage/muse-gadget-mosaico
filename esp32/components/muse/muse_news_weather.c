#include "muse_news.h"
#include "cJSON.h"
#include <stdio.h>
#include <string.h>
/* Forecast data is used directly; never synthesize a normal-service/weather claim. */
static void readable(char *out,size_t cap,const char *in) {
    size_t used=0;
    while(*in && used+1<cap) {
        if(!strncmp(in,"\\u3000",6)){out[used++]=' ';in+=6;continue;}
        unsigned char c=*in;size_t n=c<0x80?1:(c&0xe0)==0xc0?2:(c&0xf0)==0xe0?3:4;
        if(used+n>=cap)break;
        memcpy(out+used,in,n);used+=n;in+=n;
    }out[used]=0;
}
bool muse_news_weather_parse(const char *json,muse_news_result_t *result) {
    memset(result,0,sizeof(*result));cJSON *root=cJSON_Parse(json);if(!root)return false;
    cJSON *forecast=cJSON_GetArrayItem(root,0);
    cJSON *series=cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(forecast,"timeSeries"),0);
    cJSON *dates=cJSON_GetObjectItemCaseSensitive(series,"timeDefines");
    cJSON *area=cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(series,"areas"),0);
    cJSON *weathers=cJSON_GetObjectItemCaseSensitive(area,"weathers");
    cJSON *place=cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(area,"area"),"name");
    for(int i=0;i<2;i++) {
        cJSON *w=cJSON_GetArrayItem(weathers,i),*d=cJSON_GetArrayItem(dates,i);
        if(!cJSON_IsString(w)||!cJSON_IsString(d)||strlen(d->valuestring)<10)continue;
        int month=0,day=0;if(sscanf(d->valuestring+5,"%d-%d",&month,&day)!=2 || month<1 || month>12 || day<1 || day>31)continue;
        char weather[192];readable(weather,sizeof(weather),w->valuestring);
        muse_news_item_t *item=&result->items[result->count++];
        snprintf(item->title,sizeof(item->title),"%d月%d日。%sの天気は、%s",month,day,cJSON_IsString(place)?place->valuestring:"対象地域",weather);
        snprintf(item->link,sizeof(item->link),"https://www.jma.go.jp/bosai/forecast/");
    }
    cJSON_Delete(root);return result->count>0;
}
