#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define XIAO_END_SILENCE_MS 1700
#define XIAO_ENDPOINT_RATE 16000

typedef struct {
    bool speech_seen;
    int64_t quiet_since_us;
    uint32_t quiet_samples;
} xiao_voice_endpoint_t;

/* Require both recorded silence and elapsed time. Buffered DMA reads cannot
 * prematurely end a turn; any new voiced chunk restarts the silence window. */
static inline bool xiao_voice_endpoint_tick(xiao_voice_endpoint_t *ep,
                                            bool voiced, size_t frames,
                                            int64_t now_us)
{
    if (voiced) {
        ep->speech_seen = true;
        ep->quiet_since_us = 0;
        ep->quiet_samples = 0;
        return false;
    }
    if (!ep->speech_seen) return false;
    if (!ep->quiet_samples)
        ep->quiet_since_us = now_us - (int64_t)frames * 1000000 / XIAO_ENDPOINT_RATE;
    ep->quiet_samples += frames;
    return ep->quiet_samples >= XIAO_ENDPOINT_RATE * XIAO_END_SILENCE_MS / 1000 &&
           now_us - ep->quiet_since_us >= (int64_t)XIAO_END_SILENCE_MS * 1000;
}
