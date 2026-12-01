/*
 * epaper_chat.h - e-Paper I2Cモジュールへのチャット表示 (発話と回答のログ)
 *
 * CONFIG_HOMEHUB_EPAPER_I2C_CHAT が有効なボードで、ボイスノートの
 * ユーザー発話 (STT 結果) と Muse の回答を、会話ログ形式で
 * 200x200 の e-Paper に表示する。描画は専用タスクが行い、
 * 呼び出し側 (音声・通信処理) はブロックしない。
 *
 * 注意: 発話・回答の本文はシリアルログに出力しない
 * (esp32/AGENTS.md の "Caller and reply text go to captions only,
 * never the log" に従う)。ログに出るのは件数とバイト数だけ。
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ブリッジとパネルを初期化し、描画タスクを起動する。起動時に 1 回だけ呼ぶ。
 * モジュールが応答しない場合はログを残して無効化する (post は無害になる)。 */
void epaper_chat_start(void);
bool epaper_chat_is_ready(void);
/* Last completely successful display image: 200x200, row-major, MSB first,
 * 1=white. Caller owns at least 5000 bytes; no SPI reads or display changes. */
bool epaper_chat_capture(uint8_t *out, size_t cap);

/* チャットに 1 件追加する。from_user=true がユーザーの発話、
 * false が Muse の回答。text は UTF-8 (最大 1024 バイトで切り詰める)。
 * 内部でコピーするので、呼び出し側のバッファはすぐ解放してよい。 */
void epaper_chat_post(bool from_user, const char *text);

/* ヘッダーの状態表示 (UTF-8、31バイトまで)。NULLで消す。 */
void epaper_chat_set_status(const char *status_utf8);
bool epaper_chat_reply_needs_page(const char *text);

// Page-sized speech, independent of the TTS provider. Text is split on the
// same pixel layout as the panel, without cutting UTF-8 characters.
#define EPAPER_SPEECH_PAGE_BYTES 601
size_t epaper_chat_next_page(const char *text, size_t *offset, char *out, size_t cap);
bool epaper_chat_schedule_page(const char *text, unsigned page, unsigned total,
                               uint32_t generation, uint32_t frame_start,
                               uint32_t previous_frame_start);

#ifdef __cplusplus
}
#endif
