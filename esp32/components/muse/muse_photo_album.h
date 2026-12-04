#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
typedef struct _lv_obj_t lv_obj_t;
/* LVGL owner calls build/tick/open; camera worker only submits JPEG copies. */
void muse_photo_album_build(lv_obj_t *face,lv_obj_t *avatar);
void muse_photo_album_tick(void);
void muse_photo_album_open(void);
bool muse_photo_album_visible(void);
void muse_photo_album_capture(const uint8_t *jpeg,size_t len);

unsigned muse_photo_album_count(void);
bool muse_photo_album_saved(void);

void muse_photo_album_close(void);
