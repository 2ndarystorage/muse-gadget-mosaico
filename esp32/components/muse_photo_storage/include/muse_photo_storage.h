#pragma once
#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>
#define MUSE_PHOTO_DIR "/nand/data/photos"
/* Single photo-worker owner. Never formats, grows or deletes existing data. */
esp_err_t muse_photo_storage_mount(void);
esp_err_t muse_photo_storage_sync(void);

/* A single lease serializes DVP capture and all NAND/file/JPEG work.
 * After closing every FILE/DIR, idle syncs/unmounts NAND and frees SPI3 DMA. */
bool muse_photo_storage_lock(uint32_t timeout_ms);
void muse_photo_storage_unlock(void);
esp_err_t muse_photo_storage_idle(void);
