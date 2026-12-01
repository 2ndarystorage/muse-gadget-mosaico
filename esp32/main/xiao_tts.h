#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void xiao_tts_init(void);
bool xiao_tts_submit(const char *text);
bool xiao_tts_pending(void);
bool xiao_tts_ready(void);
#ifdef __cplusplus
}
#endif
