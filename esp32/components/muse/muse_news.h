#pragma once
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define MUSE_NEWS_COUNT 3
#define MUSE_NEWS_TEXT_MAX 1024
#define MUSE_NEWS_FEED "https://news.web.nhk/n-data/conf/na/rss/cat0.xml"
typedef struct { char title[256], link[384], published[80]; } muse_news_item_t;
typedef struct { int count; muse_news_item_t items[MUSE_NEWS_COUNT]; char error[96]; } muse_news_result_t;
enum { MUSE_NEWS_BREAKING, MUSE_NEWS_AI, MUSE_NEWS_ENTERTAINMENT, MUSE_NEWS_ECONOMY,
       MUSE_NEWS_LOCAL, MUSE_NEWS_SANGA, MUSE_NEWS_WEATHER, MUSE_NEWS_SPORTS,
       MUSE_NEWS_SCIENCE, MUSE_NEWS_WORLD, MUSE_NEWS_CATEGORY_COUNT };
void muse_news_select(int category);
const char *muse_news_region_name(int region);
bool muse_news_weather_parse(const char *json,muse_news_result_t *result);
/* Network calls run only on workers, never the LVGL or voice tasks. */
bool muse_news_parse(const char *xml, muse_news_result_t *result);
bool muse_news_fetch(muse_news_result_t *result);
void muse_news_init(void);
bool muse_news_start(void);
void muse_news_cancel(void);
bool muse_news_read(char *text, size_t capacity, bool *failed);
#ifdef __cplusplus
}
#endif
