#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void muse_google_tts_init(void);
bool muse_google_tts_start(const char *text);
void muse_google_tts_cancel(void);
/* Called by the chat task. The completed response is consumed in bounded chunks. */
size_t muse_google_tts_read(uint8_t *dst, size_t capacity, bool *done, bool *failed);
void muse_google_tts_status(char *dst, size_t capacity);

#ifdef __cplusplus
}
#endif
