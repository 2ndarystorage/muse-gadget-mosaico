#pragma once
#include "esp_err.h"
#define MUSE_PHOTO_DIR "/nand/data/photos"
/* Single photo-worker owner. Never formats, grows or deletes existing data. */
esp_err_t muse_photo_storage_mount(void);
esp_err_t muse_photo_storage_sync(void);
