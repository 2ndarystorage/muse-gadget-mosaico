/*
 * epaper_chat.c - e-Paper I2Cモジュールへのチャット表示
 *
 * 構成:
 *   epaper_chat_post() はメッセージをリングバッファ (最大 8 件) に積み、
 *   描画タスクへ通知するだけ。描画タスクが最新 8 件を下詰めでレイアウトし、
 *   初回は全画面、以降は時計・状態・本文ごとの差分領域を更新する。
 *   秒更新のためパネルは起動状態を維持する。
 *
 * レイアウト (200x200):
 *   y=0..17   時計、y=18..35 状態ヘッダー (黒帯に "Muse Chat" + 状態)
 *   y=40..    メッセージ列。各メッセージは話者チップ (YOU / Muse) の行と
 *             本文行 (16px グリフ、行ピッチ 19px)。画面に入る分だけ表示し、
 *             古いものは上へスクロールアウトする。
 *   本文の折り返しはピクセル幅ベース (ASCII 8px / その他 16px)。
 *   行頭禁則 (。 、 ！ ？ など) は muse_text_cjk() に従う。
 */

#include "epaper_chat.h"
#include "epaper_clock.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "esp_heap_caps.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#if CONFIG_HOMEHUB_VOICE
#include "voice_player.h"
#define speech_generation voice_player_generation
#define speech_played_frames voice_player_played_frames
#define speech_player_active voice_player_active
#define speech_player_started voice_player_started
#define SPEECH_FRAME_RATE VOICE_PLAYER_RATE
#else
// Basic e-paper chat remains usable on builds without the voice player.
#define SPEECH_FRAME_RATE 16000
static uint32_t speech_generation(void) { return 0; }
static uint32_t speech_played_frames(void) { return 0; }
static bool speech_player_active(void) { return false; }
static bool speech_player_started(void) { return false; }
#endif

#include "epaper_epd154.h"
#include "epaper_font16.h"
#include "epaper_sc18is602.h"
#include "muse_text.h"   /* components/muse: 禁則判定 muse_text_cjk() */

static const char *TAG = "epaper_chat";

#define EPAPER_SDA_GPIO   CONFIG_HOMEHUB_EPAPER_I2C_SDA_GPIO
#define EPAPER_SCL_GPIO   CONFIG_HOMEHUB_EPAPER_I2C_SCL_GPIO
#define EPAPER_I2C_ADDR   CONFIG_HOMEHUB_EPAPER_I2C_ADDR
#define EPAPER_I2C_FREQ   CONFIG_HOMEHUB_EPAPER_I2C_FREQ_HZ
#ifdef CONFIG_HOMEHUB_EPAPER_I2C_PANEL_V2
#define EPAPER_PANEL      EPAPER_PANEL_V2
#else
#define EPAPER_PANEL      EPAPER_PANEL_V1
#endif

#define MSG_MAX        8
#define MSG_TEXT_MAX   1024
#define TEXT_X         6
#define TEXT_W         (EPAPER_WIDTH - 2 * TEXT_X)   /* 188px */
#define CLOCK_H        18
#define HEADER_LINE_Y  (CLOCK_H + 1)
#define HEADER_H       36
#define CONTENT_Y      40
#define LINE_PITCH     19
#define CHIP_H         15
#define MSG_GAP        7

typedef struct {
    bool from_user;
    char text[MSG_TEXT_MAX];
} chat_msg_t;

static chat_msg_t *s_msgs;
static int s_msg_count;                 /* 有効な件数 (古い順に [0..count) ) */
static chat_msg_t *s_snap;      /* 描画タスク専用のスナップショット */
static int s_snap_count;
static char s_snap_status[32];
static SemaphoreHandle_t s_lock;
static TaskHandle_t s_task;
static volatile bool s_ready;           /* ブリッジ+パネルの初期化が済んだ */
static volatile bool s_panel_asleep;
#define SPEECH_PAGE_QUEUE 8
#define SPEECH_PAGE_LINES 8
typedef struct {
    char text[EPAPER_SPEECH_PAGE_BYTES];
    unsigned page, total;
    uint32_t generation, frame_start, trigger;
} speech_page_t;
static speech_page_t *s_pages;
static unsigned s_page_head, s_page_count;
static uint32_t s_page_generation;
static bool s_speech_mode, s_snap_speech_mode;
static speech_page_t s_current_page, s_snap_page;

static char s_status[32];
static bool s_status_dirty;
static char s_snap_clock[40], s_drawn_clock[40];
static unsigned s_clock_updates;
static bool s_display_valid, s_capture_ready;
/* Previous successful image, never a task-stack allocation. */
static uint8_t *s_displayed_fb;

static esp_err_t refresh_window(int x, int y, int w, int h)
{
    esp_err_t err = epaper_display_window(x, y, w, h);
    if (err == ESP_OK && EPAPER_PANEL == EPAPER_PANEL_V1)
        err = epaper_display_window(x, y, w, h);
    return err;
}

/* Separate bands keep a clock change from expanding a text update across
 * the whole panel. Byte alignment includes the old glyphs that must clear. */
static esp_err_t refresh_changed_band(int y0, int y1)
{
    const uint8_t *fb = epaper_framebuffer();
    const int stride = EPAPER_WIDTH / 8;
    int left = stride, right = -1, top = y1, bottom = -1;
    for (int y = y0; y < y1; y++) {
        for (int x = 0; x < stride; x++) {
            int i = y * stride + x;
            if (fb[i] == s_displayed_fb[i]) continue;
            if (x < left) left = x;
            if (x > right) right = x;
            if (y < top) top = y;
            if (y > bottom) bottom = y;
        }
    }
    if (right < 0) return ESP_OK;
    ESP_LOGI(TAG, "text partial: x=%d y=%d w=%d h=%d", left * 8, top,
             (right - left + 1) * 8, bottom - top + 1);
    return refresh_window(left * 8, top, (right - left + 1) * 8, bottom - top + 1);
}

/* ---------------- UTF-8 ---------------- */

/* s の先頭 1 文字をデコードする。戻り値は消費バイト数 (不正時は 1)。 */
static int utf8_decode(const char *s, uint32_t *cp)
{
    const uint8_t *u = (const uint8_t *)s;
    if (u[0] < 0x80) { *cp = u[0]; return 1; }
    if ((u[0] & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80) {
        *cp = ((uint32_t)(u[0] & 0x1F) << 6) | (u[1] & 0x3F); return 2;
    }
    if ((u[0] & 0xF0) == 0xE0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80) {
        *cp = ((uint32_t)(u[0] & 0x0F) << 12) | ((uint32_t)(u[1] & 0x3F) << 6) | (u[2] & 0x3F);
        return 3;
    }
    if ((u[0] & 0xF8) == 0xF0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80 && (u[3] & 0xC0) == 0x80) {
        *cp = ((uint32_t)(u[0] & 0x07) << 18) | ((uint32_t)(u[1] & 0x3F) << 12) |
              ((uint32_t)(u[2] & 0x3F) << 6) | (u[3] & 0x3F);
        return 4;
    }
    *cp = 0xFFFD;
    return 1;
}

/* ---------------- 描画部品 ---------------- */

/* グリフを 1 つ描く。color は EPAPER_BLACK / EPAPER_WHITE。
 * フォントに無い文字は中空の四角 (豆腐) を描く。 */
static void draw_glyph(int x, int y, uint32_t cp, int color)
{
    const uint8_t *g = epaper_font16_glyph(cp);
    if (!g) {
        epaper_fb_draw_rect(x + 1, y + 1, x + 13, y + 13, color);
        return;
    }
    for (int row = 0; row < 16; row++) {
        uint16_t bits = ((uint16_t)g[row * 2] << 8) | g[row * 2 + 1];
        for (int col = 0; col < 16; col++) {
            if (bits & (0x8000 >> col)) epaper_fb_draw_pixel(x + col, y + row, color);
        }
    }
}

/* ASCII 文字列を描く (チップとヘッダー用)。 */
static void draw_ascii(int x, int y, const char *s, int color)
{
    for (; *s; s++) {
        draw_glyph(x, y, (uint8_t)*s, color);
        x += 8;
    }
}

/* 1 行分のテキスト (バイト範囲) を描く。 */
static void draw_text_line_color(int x, int y, const char *text, int len, int color)
{
    int cx = x;
    int i = 0;
    while (i < len) {
        uint32_t cp;
        int n = utf8_decode(text + i, &cp);
        if (cp == '\t') cp = ' ';
        draw_glyph(cx, y, cp, color);
        cx += epaper_font16_advance(cp);
        i += n;
    }
}

static void draw_text_line(int x, int y, const char *text, int len)
{
    draw_text_line_color(x, y, text, len, EPAPER_BLACK);
}
static int text_width(const char *text)
{
    int width = 0;
    while (*text) {
        uint32_t cp;int n = utf8_decode(text, &cp);
        width += epaper_font16_advance(cp == '\t' ? ' ' : cp);text += n;
    }
    return width;
}

/* テキストを TEXT_W に折り返したときの行数を数え、各行の開始位置と
 * バイト長を lines[] に記録する。戻り値は行数 (max_lines で打ち切り)。 */
typedef struct { int off; int len; } line_span_t;

static int wrap_text(const char *text, line_span_t *lines, int max_lines)
{
    int nlines = 0;
    int i = 0, line_start = 0, line_w = 0, line_len = 0;
    while (text[i] && nlines < max_lines) {
        uint32_t cp;
        int n = utf8_decode(text + i, &cp);
        if (cp == '\n') {
            lines[nlines++] = (line_span_t){ line_start, line_len };
            i += n;
            line_start = i; line_w = 0; line_len = 0;
            continue;
        }
        int adv = epaper_font16_advance(cp == '\t' ? ' ' : cp);
        if (line_w + adv > TEXT_W) {
            /* 行頭禁則: 閉じ punctuation は前の行にぶら下げる */
            if (muse_text_cjk(text + i) == MUSE_TEXT_CJK_CLOSE) {
                line_len += n;
                i += n;
                lines[nlines++] = (line_span_t){ line_start, line_len };
                line_start = i; line_w = 0; line_len = 0;
                continue;
            }
            lines[nlines++] = (line_span_t){ line_start, line_len };
            line_start = i; line_w = 0; line_len = 0;
            if (cp == ' ') { i += n; line_start = i; continue; }  /* 行頭の空白は捨てる */
        }
        line_w += adv;
        line_len += n;
        i += n;
    }
    if (line_len > 0 && nlines < max_lines) {
        lines[nlines++] = (line_span_t){ line_start, line_len };
    }
    return nlines;
}

/* Same wrapping for speech and the panel: at most eight 19px rows. */
size_t epaper_chat_next_page(const char *text, size_t *offset, char *out, size_t cap)
{
    if (!text || !offset || !out || cap < EPAPER_SPEECH_PAGE_BYTES) return 0;
    size_t total = strlen(text), start = *offset;
    while (start < total && (text[start] == ' ' || text[start] == '\n' || text[start] == '\r' || text[start] == '\t')) start++;
    if (start >= total) { *offset = total; out[0] = 0; return 0; }
    line_span_t rows[SPEECH_PAGE_LINES + 1];
    int count = wrap_text(text + start, rows, SPEECH_PAGE_LINES + 1);
    size_t take = count > SPEECH_PAGE_LINES ? (size_t)rows[SPEECH_PAGE_LINES].off : total - start;
    // Prefer a sentence/word boundary in the latter half of a full page.
    if (start + take < total) {
        size_t sentence = 0, space = 0;
        for (size_t i = 0; i < take;) {
            uint32_t cp; int n = utf8_decode(text + start + i, &cp);
            i += n;
            if (cp == 0x3002 || cp == 0xff01 || cp == 0xff1f || cp == '!' || cp == '?' || cp == '\n') sentence = i;
            else if (cp == ' ' || cp == ',') space = i;
        }
        if (sentence >= take / 2) take = sentence;
        else if (space >= take * 3 / 4) take = space;
    }
    if (!take || take >= cap) return 0;
    memcpy(out, text + start, take); out[take] = 0;
    *offset = start + take;
    return take;
}

/* Called under s_lock. Return true only when the rendered page changes. */
static bool advance_speech_page(void)
{
    if (!s_pages || !s_page_count) return false;
    speech_page_t *p = &s_pages[s_page_head];
    uint32_t generation = speech_generation();
    if (p->generation != generation || (!speech_player_active() && speech_played_frames() < p->frame_start)) {
        s_page_count = 0;
        return false;
    }
    if (p->page > 1 && (!speech_player_started() || speech_played_frames() < p->trigger)) return false;
    s_current_page = *p;
    s_speech_mode = true;
    s_page_head = (s_page_head + 1) % SPEECH_PAGE_QUEUE;
    s_page_count--;
    ESP_LOGI(TAG, "speech page %u/%u: frame=%u played=%u", p->page, p->total,
             (unsigned)p->frame_start, (unsigned)speech_played_frames());
    return true;
}

/* ---------------- レンダリング ---------------- */

#define MAX_LINES_PER_MSG 24

/* 全メッセージを描く。収まらない古いメッセージは途中から表示する。 */
static void render(void)
{
    epaper_fb_clear(EPAPER_WHITE);
    epaper_fb_fill_rect(0, 0, EPAPER_WIDTH - 1, CLOCK_H - 1, EPAPER_BLACK);
    draw_text_line_color(TEXT_X, 1, s_snap_clock, strlen(s_snap_clock), EPAPER_WHITE);

    if (s_snap_speech_mode) {
        epaper_fb_fill_rect(0, CLOCK_H, EPAPER_WIDTH - 1, HEADER_H - 1, EPAPER_BLACK);
        const char *label = s_snap_status[0] ? s_snap_status : "Muse";
        draw_text_line_color(6, HEADER_LINE_Y, label, strlen(label), EPAPER_WHITE);
        char counter[24];
        snprintf(counter, sizeof(counter), "%u/%u", s_snap_page.page, s_snap_page.total);
        draw_ascii(EPAPER_WIDTH - 6 - (int)strlen(counter) * 8, HEADER_LINE_Y, counter, EPAPER_WHITE);
        line_span_t rows[SPEECH_PAGE_LINES];
        int count = wrap_text(s_snap_page.text, rows, SPEECH_PAGE_LINES);
        for (int i = 0; i < count; i++)
            draw_text_line(TEXT_X, CONTENT_Y + i * LINE_PITCH, s_snap_page.text + rows[i].off, rows[i].len);
        return;
    }
    /* ヘッダー */
    epaper_fb_fill_rect(0, CLOCK_H, EPAPER_WIDTH - 1, HEADER_H - 1, EPAPER_BLACK);
    draw_ascii(6, HEADER_LINE_Y, "Muse Chat", EPAPER_WHITE);
    if (s_snap_status[0]) {
        int w = text_width(s_snap_status);
        draw_text_line_color(EPAPER_WIDTH - 6 - w, HEADER_LINE_Y, s_snap_status, strlen(s_snap_status), EPAPER_WHITE);
    }

    /* 各メッセージの行数を先に数える */
    static line_span_t spans[MSG_MAX][MAX_LINES_PER_MSG];
    int lines_of[MSG_MAX];
    int cost_of[MSG_MAX];   /* チップ行 + 本文行のピクセル高さ */
    for (int m = 0; m < s_snap_count; m++) {
        lines_of[m] = wrap_text(s_snap[m].text, spans[m], MAX_LINES_PER_MSG);
        cost_of[m] = CHIP_H + 2 + lines_of[m] * LINE_PITCH + MSG_GAP;
    }

    /* 下詰め: 入るだけ新しい側から残す */
    int avail = EPAPER_HEIGHT - CONTENT_Y;
    // A long newest answer must remain visible instead of making every
    // entry disappear. Show its opening lines within the available height.
    int newest = s_snap_count - 1;
    if (newest >= 0 && cost_of[newest] > avail) {
        int fit = (avail - CHIP_H - 2 - MSG_GAP) / LINE_PITCH;
        lines_of[newest] = fit;
        cost_of[newest] = CHIP_H + 2 + fit * LINE_PITCH + MSG_GAP;
    }
    int first = newest;
    int used = 0;
    while (first >= 0 && used + cost_of[first] <= avail) {
        used += cost_of[first];
        first--;
    }
    first++;

    int latest_user = -1;
    for (int m = 0; m < s_snap_count; m++) if (s_snap[m].from_user) latest_user = m;
    int y = CONTENT_Y + (avail - used);
    if (latest_user >= 0) { first = latest_user; y = CONTENT_Y; }
    for (int m = first; m < s_snap_count; m++) {
        int room = (EPAPER_HEIGHT - y - CHIP_H - 2 - MSG_GAP) / LINE_PITCH;
        if (room <= 0) break;
        int visible = lines_of[m] < room ? lines_of[m] : room;
        /* 話者チップ */
        if (s_snap[m].from_user) {
            epaper_fb_fill_rect(TEXT_X, y, TEXT_X + 33, y + CHIP_H - 1, EPAPER_BLACK);
            draw_ascii(TEXT_X + 5, y, "YOU", EPAPER_WHITE);
        } else {
            epaper_fb_draw_rect(TEXT_X, y, TEXT_X + 53, y + CHIP_H - 1, EPAPER_BLACK);
            draw_ascii(TEXT_X + 5, y, "Muse", EPAPER_BLACK);
        }
        y += CHIP_H + 2;
        for (int l = 0; l < visible; l++) {
            draw_text_line(TEXT_X, y, s_snap[m].text + spans[m][l].off, spans[m][l].len);
            y += LINE_PITCH;
        }
        y += MSG_GAP;
    }
}

static void show_now(void)
{
    if (!s_ready) return;
    if (s_panel_asleep) {
        if (epaper_epd154_init(EPAPER_PANEL) != ESP_OK) {
            ESP_LOGW(TAG, "panel re-init failed");
            return;
        }
        s_panel_asleep = false;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memcpy(s_snap, s_msgs, MSG_MAX * sizeof(*s_msgs));
    s_snap_count = s_msg_count;
    memcpy(s_snap_status, s_status, sizeof(s_status));
    s_status_dirty = false;
    s_snap_speech_mode = s_speech_mode;
    s_snap_page = s_current_page;
    xSemaphoreGive(s_lock);
    epaper_clock_text(s_snap_clock, sizeof(s_snap_clock));
    render();
    bool full = !s_display_valid;
    esp_err_t err;
    if (full) {
        err = epaper_display_full();
    } else {
        err = refresh_changed_band(0, CLOCK_H);
        if (err == ESP_OK) err = refresh_changed_band(CLOCK_H, HEADER_H);
        if (err == ESP_OK) err = refresh_changed_band(HEADER_H, EPAPER_HEIGHT);
    }
    if (err == ESP_OK) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        memcpy(s_displayed_fb, epaper_framebuffer(), EPAPER_FB_SIZE);
        s_capture_ready = true;
        xSemaphoreGive(s_lock);
        s_display_valid = true;
        snprintf(s_drawn_clock, sizeof(s_drawn_clock), "%s", s_snap_clock);
        ESP_LOGI(TAG, "clock displayed: %s", s_drawn_clock);
        ESP_LOGI(TAG, "display refreshed (%s): %d message(s)", full ? "full" : "partial", s_snap_count);
        if (full) s_clock_updates = 0;
    } else {
        s_display_valid = false;
        xSemaphoreTake(s_lock, portMAX_DELAY);s_capture_ready = false;xSemaphoreGive(s_lock);
        s_drawn_clock[0] = 0;
        ESP_LOGW(TAG, "display refresh failed; full recovery scheduled");
    }
}

/* The framebuffer retains the conversation. Only clock pixels are changed.
 * V1 swaps two image RAM banks: update both so old seconds cannot reappear. */
static void show_clock(const char *clock)
{
    size_t len = strlen(clock);
    if (!s_display_valid || !s_drawn_clock[0] || s_panel_asleep || s_clock_updates >= 300) {
        s_display_valid = false;
        show_now();
        return;
    }
    bool seconds_only = len == strlen(s_drawn_clock) && len >= 2 &&
                        !strncmp(clock, s_drawn_clock, len - 2);
    int x = seconds_only ? 128 : 0;
    int w = seconds_only ? 32 : 168;
    epaper_fb_fill_rect(x, 0, x + w - 1, CLOCK_H - 1, EPAPER_BLACK);
    draw_text_line_color(TEXT_X, 1, clock, (int)len, EPAPER_WHITE);
    esp_err_t err = refresh_window(x, 0, w, CLOCK_H);
    if (err == ESP_OK) {
        snprintf(s_drawn_clock, sizeof(s_drawn_clock), "%s", clock);
        xSemaphoreTake(s_lock, portMAX_DELAY);
        memcpy(s_displayed_fb, epaper_framebuffer(), EPAPER_FB_SIZE);
        s_capture_ready = true;
        xSemaphoreGive(s_lock);
        s_clock_updates++;
        ESP_LOGI(TAG, "clock partial %s: %s", seconds_only ? "seconds" : "header", clock);
    } else {
        s_display_valid = false;
        xSemaphoreTake(s_lock, portMAX_DELAY);s_capture_ready = false;xSemaphoreGive(s_lock);
        s_drawn_clock[0] = 0; /* Recover with a complete redraw next iteration. */
        ESP_LOGW(TAG, "clock partial failed; full refresh scheduled");
    }
}

/* Invalidate the handle under the same lock used by publishers before
 * freeing this task. A missing module must not leave a stale notify target. */
static void disable_display_task(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_task = NULL;
    s_ready = false;
    xSemaphoreGive(s_lock);
    vTaskDelete(NULL);
}

static void epaper_chat_task(void *arg)
{
    (void)arg;
    esp_err_t err = sc18is602_init(EPAPER_SDA_GPIO, EPAPER_SCL_GPIO,
                                   (uint8_t)EPAPER_I2C_ADDR, EPAPER_I2C_FREQ);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SC18IS602B not responding at 0x%02X (SDA=%d SCL=%d): %s; e-paper chat disabled",
                 EPAPER_I2C_ADDR, EPAPER_SDA_GPIO, EPAPER_SCL_GPIO, esp_err_to_name(err));
        disable_display_task();
        return;
    }
    if (epaper_epd154_init(EPAPER_PANEL) != ESP_OK) {
        ESP_LOGE(TAG, "panel init failed; e-paper chat disabled");
        disable_display_task();
        return;
    }
    s_ready = true;
    ESP_LOGI(TAG, "e-paper chat ready (addr=0x%02X SDA=%d SCL=%d panel=V%d)",
             EPAPER_I2C_ADDR, EPAPER_SDA_GPIO, EPAPER_SCL_GPIO,
             EPAPER_PANEL == EPAPER_PANEL_V2 ? 2 : 1);
    show_now();   /* 起動画面 (ヘッダーのみ) */

    for (;;) {
        /* 更新が来るまで眠る。表示中に来た更新は終わってから続けて処理する */
        bool notified = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(50)) > 0;
        xSemaphoreTake(s_lock, portMAX_DELAY);
        bool changed = advance_speech_page();
        bool speaking = s_speech_mode;
        bool status_changed = s_status_dirty;
        xSemaphoreGive(s_lock);
        char clock[40];epaper_clock_text(clock, sizeof(clock));
        bool clock_changed = strcmp(clock, s_drawn_clock) != 0;
        if (changed || status_changed || (notified && !speaking)) show_now();
        else if (clock_changed) show_clock(clock);
    }
}

/* ---------------- 公開 API ---------------- */

void epaper_chat_start(void)
{
    if (s_lock) return;
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return;
    unsigned caps = MALLOC_CAP_8BIT;
#if CONFIG_SPIRAM
    caps |= MALLOC_CAP_SPIRAM;
#endif
    s_msgs = heap_caps_calloc(MSG_MAX, sizeof(*s_msgs), caps);
    s_snap = heap_caps_calloc(MSG_MAX, sizeof(*s_snap), caps);
    s_displayed_fb = heap_caps_calloc(EPAPER_FB_SIZE, 1, caps);
    if (!s_msgs || !s_snap || !s_displayed_fb) {
        free(s_msgs);free(s_snap);free(s_displayed_fb);
        s_msgs=NULL;s_snap=NULL;s_displayed_fb=NULL;
        ESP_LOGE(TAG, "chat buffers unavailable; e-paper chat disabled");return;
    }
    s_pages = heap_caps_calloc(SPEECH_PAGE_QUEUE, sizeof(*s_pages), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (xTaskCreate(epaper_chat_task, "epaper_chat", 6144, NULL, 4, &s_task) != pdPASS) {
        s_task = NULL;
        ESP_LOGE(TAG, "chat task allocation failed; e-paper chat disabled");
    }
}

void epaper_chat_post(bool from_user, const char *text)
{
    if (!text || !s_lock || !s_msgs) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (from_user && !speech_player_active()) { s_speech_mode = false; s_page_count = 0; }
    if (s_msg_count == MSG_MAX) {
        memmove(&s_msgs[0], &s_msgs[1], sizeof(chat_msg_t) * (MSG_MAX - 1));
        s_msg_count = MSG_MAX - 1;
    }
    chat_msg_t *msg = &s_msgs[s_msg_count++];
    msg->from_user = from_user;
    /* UTF-8 の途中で切らない */
    size_t len = strlen(text);
    if (len >= MSG_TEXT_MAX) {
        len = MSG_TEXT_MAX - 4;
        while (len > 0 && (text[len] & 0xC0) == 0x80) len--;
        memcpy(msg->text, text, len);
        memcpy(msg->text + len, "...", 4);   /* 終端 NUL 込み */
    } else {
        memcpy(msg->text, text, len + 1);
    }
    int count = s_msg_count;
    unsigned bytes = (unsigned)strlen(msg->text);
    if (s_task) xTaskNotifyGive(s_task);
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "post: %s, %u bytes (log has %d)", from_user ? "user" : "Muse",
             bytes, count);
}

void epaper_chat_set_status(const char *status_utf8)
{
    if (!s_lock) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const char *next = status_utf8 ? status_utf8 : "";
    if (!strcmp(s_status, next)) { xSemaphoreGive(s_lock);return; }
    s_status_dirty = true;
    if (status_utf8 && !strcmp(status_utf8, "Listening")) {
        s_speech_mode = false; s_page_count = 0;
    }
    if (status_utf8) {
        strncpy(s_status, status_utf8, sizeof(s_status) - 1);
        s_status[sizeof(s_status) - 1] = '\0';
    } else {
        s_status[0] = '\0';
    }
    if (s_task) xTaskNotifyGive(s_task);
    xSemaphoreGive(s_lock);
}

bool epaper_chat_is_ready(void) { return s_ready; }

bool epaper_chat_schedule_page(const char *text, unsigned page, unsigned total,
                               uint32_t generation, uint32_t frame_start,
                               uint32_t previous_frame_start)
{
    if (!s_lock || !s_ready || !s_pages || !text || strlen(text) >= EPAPER_SPEECH_PAGE_BYTES) return false;
    for (unsigned tries = 0; tries < 500; tries++) {
        if (!speech_player_active() || speech_generation() != generation) return false;
        xSemaphoreTake(s_lock, portMAX_DELAY);
        if (s_page_generation != generation) {
            s_page_generation = generation; s_page_count = s_page_head = 0;
        }
        if (s_page_count < SPEECH_PAGE_QUEUE) {
            speech_page_t *p = &s_pages[(s_page_head + s_page_count) % SPEECH_PAGE_QUEUE];
            snprintf(p->text, sizeof(p->text), "%s", text);
            p->page = page; p->total = total; p->generation = generation; p->frame_start = frame_start;
            // Begin the slow refresh ahead of the audio boundary, bounded to
            // half the previous page so a short page remains readable.
            uint32_t lead = (frame_start - previous_frame_start) / 2;
            if (lead > SPEECH_FRAME_RATE * 3) lead = SPEECH_FRAME_RATE * 3;
            p->trigger = frame_start - lead;
            s_page_count++;
            if (s_task) xTaskNotifyGive(s_task);
            xSemaphoreGive(s_lock);
            return true;
        }
        xSemaphoreGive(s_lock);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    ESP_LOGW(TAG, "speech page queue full");
    return false;
}

// A short reply may fit a speech page but not below the current question.
// In that case use a dedicated answer page after showing the question first.
bool epaper_chat_reply_needs_page(const char *text)
{
    if (!s_lock || !s_msgs || !text) return false;
    line_span_t rows[SPEECH_PAGE_LINES + 1];
    int reply_rows = wrap_text(text, rows, SPEECH_PAGE_LINES + 1);
    int question_rows = 0;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (int i = s_msg_count - 1; i >= 0; --i) if (s_msgs[i].from_user) {
        question_rows = wrap_text(s_msgs[i].text, rows, SPEECH_PAGE_LINES + 1);break;
    }
    xSemaphoreGive(s_lock);
    int cost = CHIP_H + 2 + reply_rows * LINE_PITCH + MSG_GAP;
    if (question_rows) cost += CHIP_H + 2 + question_rows * LINE_PITCH + MSG_GAP;
    return cost > EPAPER_HEIGHT - CONTENT_Y;
}

bool epaper_chat_capture(uint8_t *out, size_t cap)
{
    if (!s_lock || !s_displayed_fb || !out || cap < EPAPER_FB_SIZE) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool ready = s_capture_ready;
    if (ready) memcpy(out, s_displayed_fb, EPAPER_FB_SIZE);
    xSemaphoreGive(s_lock);
    return ready;
}
