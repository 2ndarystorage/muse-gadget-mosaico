#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define XIAO_BLE_TEXT_MAX 3000
#define XIAO_BLE_PAYLOAD_MAX (64 + XIAO_BLE_TEXT_MAX)
typedef struct {
    uint32_t job;
    size_t expected, used;
    uint8_t bytes[XIAO_BLE_PAYLOAD_MAX + 1];
} xiao_ble_packet_t;
/* BEGIN 01 lengthLE16 jobLE32; DATA 02 offsetLE16 bytes; COMMIT 03;
 * CANCEL 04. The payload is the 64 ASCII token bytes followed by UTF-8. */
static inline void xiao_ble_packet_reset(xiao_ble_packet_t *p) {
    volatile uint8_t *b=(volatile uint8_t *)p;
    for(size_t i=0;i<sizeof(*p);i++)b[i]=0;
}
static inline bool xiao_ble_utf8(const uint8_t *s,size_t n) {
    for(size_t i=0;i<n;) {
        uint8_t c=s[i++];if(!c)return false;if(c<0x80)continue;
        unsigned more;uint32_t cp,min;
        if(c>=0xc2 && c<=0xdf){more=1;cp=c&31;min=0x80;}
        else if(c>=0xe0 && c<=0xef){more=2;cp=c&15;min=0x800;}
        else if(c>=0xf0 && c<=0xf4){more=3;cp=c&7;min=0x10000;}
        else return false;
        if(i+more>n)return false;
        while(more--){uint8_t d=s[i++];if((d&0xc0)!=0x80)return false;cp=(cp<<6)|(d&63);}
        if(cp<min || cp>0x10ffff || (cp>=0xd800 && cp<=0xdfff))return false;
    }
    return true;
}
/* -1 invalid/reset, 0 accepted fragment, 1 complete valid text. */
static inline int xiao_ble_packet_feed(xiao_ble_packet_t *p,const uint8_t *b,size_t n) {
    if(!n)goto bad;
    if(b[0]==1) {
        xiao_ble_packet_reset(p);
        if(n!=7)goto bad;
        p->expected=b[1]|((size_t)b[2]<<8);
        p->job=b[3]|((uint32_t)b[4]<<8)|((uint32_t)b[5]<<16)|((uint32_t)b[6]<<24);
        if(p->expected<=64 || p->expected>XIAO_BLE_PAYLOAD_MAX)goto bad;
        return 0;
    }
    if(b[0]==4 && n==1){xiao_ble_packet_reset(p);return 0;}
    if(!p->expected)goto bad;
    if(b[0]==2) {
        if(n<=3)goto bad;
        size_t offset=b[1]|((size_t)b[2]<<8);
        if(offset!=p->used || n-3>p->expected-p->used)goto bad;
        memcpy(p->bytes+p->used,b+3,n-3);p->used+=n-3;return 0;
    }
    if(b[0]==3 && n==1 && p->used==p->expected &&
       xiao_ble_utf8(p->bytes+64,p->used-64)) {p->bytes[p->used]=0;return 1;}
 bad:xiao_ble_packet_reset(p);return -1;
}
