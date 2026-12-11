#include "lvgl.h"
#include "muse_news_menu.h"
#include "muse_news.h"
#include "muse_settings.h"
#include "muse_voice.h"
#include <stdio.h>
#include <string.h>
LV_FONT_DECLARE(muse_font_jp_ui_16);
static lv_obj_t *panel,*message;
static void home(lv_event_t *e);
static void settings(lv_event_t *e);
static void close_menu(lv_event_t *e){(void)e;lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);}
static void text(lv_obj_t *parent,const char *s,int y) {
    lv_obj_t *t=lv_label_create(parent);lv_obj_set_width(t,440);lv_label_set_text(t,s);
    lv_obj_set_style_text_font(t,&muse_font_jp_ui_16,0);lv_obj_set_style_text_color(t,lv_color_white(),0);
    lv_obj_align(t,LV_ALIGN_TOP_MID,0,y);
}
static void button(const char *s,int x,int y,int w,lv_event_cb_t cb,int data) {
    lv_obj_t *b=lv_button_create(panel);lv_obj_set_size(b,w,54);lv_obj_set_pos(b,x,y);
    lv_obj_set_style_bg_color(b,lv_color_hex(0x243d61),0);
    lv_obj_t *t=lv_label_create(b);lv_label_set_text(t,s);lv_obj_set_style_text_font(t,&muse_font_jp_ui_16,0);lv_obj_center(t);
    lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,(void *)(intptr_t)data);
}
static void page(const char *title) {
    if(!panel){panel=lv_obj_create(lv_layer_top());lv_obj_remove_style_all(panel);lv_obj_set_size(panel,480,480);lv_obj_set_style_bg_opa(panel,LV_OPA_COVER,0);lv_obj_set_style_bg_color(panel,lv_color_hex(0x101a2c),0);lv_obj_remove_flag(panel,LV_OBJ_FLAG_SCROLLABLE);}
    message=NULL;lv_obj_clean(panel);lv_obj_remove_flag(panel,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(panel);text(panel,title,16);
}
static void read_news(lv_event_t *e) {
    int category=(int)(intptr_t)lv_event_get_user_data(e);
    if(muse_voice_news_category(category))close_menu(NULL);
    else if(message)lv_label_set_text(message,"会話の終了後に選んでください");
}
static void train(lv_event_t *e) {
    (void)e;page("田園都市線 · 東急電鉄の公式運行情報");
    const char *url="https://www.tokyu.co.jp/unten2/unten.html";
    lv_obj_t *qr=lv_qrcode_create(panel);lv_qrcode_set_size(qr,244);
    lv_qrcode_set_dark_color(qr,lv_color_black());lv_qrcode_set_light_color(qr,lv_color_white());
    lv_qrcode_update(qr,url,strlen(url));lv_obj_align(qr,LV_ALIGN_TOP_MID,0,64);
    text(panel,"スマホでQRを読み取り、公式サイトで\n最新の運行状況を確認してください。",330);
    button("戻る",16,410,212,home,0);button("閉じる",252,410,212,close_menu,0);
}
static void other(lv_event_t *e) {
    (void)e;page("その他のニュース");
    button("スポーツ",30,90,420,read_news,MUSE_NEWS_SPORTS);
    button("科学・文化",30,158,420,read_news,MUSE_NEWS_SCIENCE);
    button("国際ニュース",30,226,420,read_news,MUSE_NEWS_WORLD);
    button("戻る",16,410,212,home,0);button("閉じる",252,410,212,close_menu,0);
}
static void count_choice(lv_event_t *e){(void)e;muse_settings_set_news_count(muse_settings_news_count()%3+1);settings(NULL);}
static void region_choice(lv_event_t *e){(void)e;muse_settings_set_news_region((muse_settings_news_region()+1)%4);settings(NULL);}
static void tts_choice(lv_event_t *e){(void)e;muse_settings_set_tts_provider((muse_settings_tts_provider()+1)%3);settings(NULL);}
static void settings(lv_event_t *e) {
    (void)e;page("ニュースの設定");char s[96];
    snprintf(s,sizeof(s),"読み上げる件数：%d件",muse_settings_news_count());button(s,30,80,420,count_choice,0);
    snprintf(s,sizeof(s),"地方・天気の地域：%s",muse_news_region_name(muse_settings_news_region()));button(s,30,148,420,region_choice,0);
    const char *names[]={"Google","OpenAI","字幕のみ"};
    snprintf(s,sizeof(s),"読み上げ：%s",names[muse_settings_tts_provider()%3]);button(s,30,216,420,tts_choice,0);
    text(panel,"地域は 川崎市 → 京都市 → 東京都 → 大阪市\n路線：田園都市線（公式サイトを確認）",296);
    button("戻る",16,410,212,home,0);button("閉じる",252,410,212,close_menu,0);
}
static void home(lv_event_t *e) {
    (void)e;page("ニュース");
    static const char *names[]={"ニュース速報","AIニュース","芸能ニュース","経済ニュース","地方ニュース","京都サンガニュース","天気予報","電車運行情報","その他","設定"};
    for(int i=0;i<10;i++)button(names[i],16+(i%2)*236,56+(i/2)*66,212,
        i==7?train:i==8?other:i==9?settings:read_news,i);
    message=lv_label_create(panel);lv_obj_set_width(message,440);lv_obj_align(message,LV_ALIGN_TOP_MID,0,389);
    lv_obj_set_style_text_font(message,&muse_font_jp_ui_16,0);lv_obj_set_style_text_color(message,lv_color_hex(0xffc56e),0);lv_label_set_text(message,"");
    button("閉じる",16,418,448,close_menu,0);
}
void muse_news_menu_show(void){home(NULL);}
