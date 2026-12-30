#pragma once
#include <stdbool.h>
#include <stddef.h>
#define MUSE_DEEPSEEK_CHAT_MODEL "deepseek-flash"
#define MUSE_GLM_CHAT_MODEL "glm-5.4"
#define MUSE_GEMINI_CHAT_MODEL "gemini-helium"
#ifdef __cplusplus
extern "C" {
#endif
void muse_openai_chat_init(void);
bool muse_openai_chat_start(const char *text);
bool muse_openai_vision_start(void);
void muse_openai_chat_cancel(void);
void muse_openai_chat_clear(void);
/* Nonblocking: true only when this request has finished. */
bool muse_openai_chat_reply(char *text, size_t capacity, bool *failed);
void muse_openai_chat_status(char *text, size_t capacity);
#ifdef __cplusplus
}
#endif
