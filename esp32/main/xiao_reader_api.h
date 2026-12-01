#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void xiao_reader_api_start(void);
void xiao_reader_event(const char *role, const char *text);
void xiao_reader_busy(bool busy);
bool xiao_reader_is_busy(void);
bool xiao_reader_try_busy(void);
bool xiao_reader_token_matches(const uint8_t *candidate,size_t len);
bool xiao_reader_console(const char *line);
#ifdef __cplusplus
}
#endif
