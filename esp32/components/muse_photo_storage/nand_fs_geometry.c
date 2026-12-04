// SPDX-License-Identifier: Apache-2.0
#include "nand_fs_geometry.h"
#include "littlefs/lfs.h"
#include "sdkconfig.h"
#include <stdlib.h>

static int probe_read(const struct lfs_config *cfg, lfs_block_t block,
    lfs_off_t off, void *data, lfs_size_t bytes)
{
    esp_blockdev_handle_t dev = cfg->context;
    uint64_t address = (uint64_t)block * cfg->block_size + off;
    if (address > dev->geometry.disk_size || bytes > dev->geometry.disk_size - address)
        return LFS_ERR_IO;
    return dev->ops->read(dev, data, bytes, address, bytes) == ESP_OK ? 0 : LFS_ERR_IO;
}
static int deny_prog(const struct lfs_config *cfg, lfs_block_t block,
    lfs_off_t off, const void *data, lfs_size_t bytes)
{ (void)cfg; (void)block; (void)off; (void)data; (void)bytes; return LFS_ERR_IO; }
static int deny_erase(const struct lfs_config *cfg, lfs_block_t block)
{ (void)cfg; (void)block; return LFS_ERR_IO; }
static int probe_sync(const struct lfs_config *cfg)
{ (void)cfg; return 0; }

esp_err_t mosaico_nand_fs_geometry_pin(esp_blockdev_handle_t dev)
{
    if (!dev || !dev->ops || !dev->ops->read || !dev->geometry.erase_size)
        return ESP_ERR_INVALID_ARG;
    /* The probe uses upstream LittleFS's supported block_count=0 auto-detect.
     * It cannot format, grow, erase or program the medium. The configured
     * driver bounds every read even before the superblock is validated. */
    lfs_t *fs = calloc(1, sizeof(*fs));
    struct lfs_config *cfg = calloc(1, sizeof(*cfg));
    if (!fs || !cfg) { free(fs); free(cfg); return ESP_ERR_NO_MEM; }
    cfg->context = dev; cfg->read = probe_read; cfg->prog = deny_prog;
    cfg->erase = deny_erase; cfg->sync = probe_sync;
    cfg->read_size = dev->geometry.read_size;
    cfg->prog_size = dev->geometry.write_size;
    cfg->block_size = dev->geometry.erase_size;
    cfg->cache_size = cfg->block_size < CONFIG_LITTLEFS_CACHE_SIZE ?
        cfg->block_size : CONFIG_LITTLEFS_CACHE_SIZE;
    cfg->lookahead_size = CONFIG_LITTLEFS_LOOKAHEAD_SIZE;
    cfg->block_cycles = CONFIG_LITTLEFS_BLOCK_CYCLES;
    int res = lfs_mount(fs, cfg);
    esp_err_t err = ESP_FAIL;
    if (res == 0) {
        uint64_t stored = (uint64_t)fs->block_count * cfg->block_size;
        if (stored && stored <= dev->geometry.disk_size) {
            dev->geometry.disk_size = stored;
            err = ESP_OK;
        } else err = ESP_ERR_INVALID_SIZE;
        if (lfs_unmount(fs) != 0) err = ESP_FAIL;
    }
    free(cfg); free(fs);
    return err;
}
