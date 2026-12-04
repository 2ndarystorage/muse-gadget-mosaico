// SPDX-License-Identifier: Apache-2.0
/* Mosaico NAND pins and LittleFS block-device mounting from Espressif's BSP.
 * Preserve the on-media geometry; no automatic formatting or growth. */
#include "muse_photo_storage.h"
#include "nand_fs_geometry.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_blockdev.h"
#include "esp_littlefs.h"
#include "spi_nand_flash.h"
#include "esp_log.h"
#include <sys/stat.h>
#include <errno.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
static esp_blockdev_handle_t dev;
static spi_device_handle_t spi;
static bool mounted,bus_initialized;
static StaticSemaphore_t io_buffer;
static SemaphoreHandle_t io_mutex;
static portMUX_TYPE io_init_lock=portMUX_INITIALIZER_UNLOCKED;
bool muse_photo_storage_lock(uint32_t timeout_ms) {
    portENTER_CRITICAL(&io_init_lock);
    if(!io_mutex)io_mutex=xSemaphoreCreateMutexStatic(&io_buffer);
    portEXIT_CRITICAL(&io_init_lock);
    return io_mutex && xSemaphoreTake(io_mutex,pdMS_TO_TICKS(timeout_ms))==pdTRUE;
}
void muse_photo_storage_unlock(void){xSemaphoreGive(io_mutex);}
esp_err_t muse_photo_storage_idle(void) {
    esp_err_t e;
    if(mounted) {
        e=muse_photo_storage_sync();if(e!=ESP_OK)return e;
        e=esp_vfs_littlefs_unregister_blockdev(dev);if(e!=ESP_OK)return e;
        mounted=false;dev=NULL; /* unregister owns and releases the blockdev */
    }
    if(spi) {e=spi_bus_remove_device(spi);if(e!=ESP_OK)return e;spi=NULL;}
    if(bus_initialized) {e=spi_bus_free(SPI3_HOST);if(e!=ESP_OK)return e;bus_initialized=false;ESP_LOGI("muse.photos","SPI3 DMA released");}
    return ESP_OK;
}
static esp_err_t mkdir_ok(const char *path) {
    if (mkdir(path,0755)==0) return ESP_OK;
    struct stat st;
    return errno==EEXIST && stat(path,&st)==0 && S_ISDIR(st.st_mode)?ESP_OK:ESP_FAIL;
}
esp_err_t muse_photo_storage_mount(void) {
    if(mounted)return ESP_OK;
    esp_err_t cleanup=muse_photo_storage_idle();if(cleanup!=ESP_OK)return cleanup;
    for(int pin=24;pin<=25;pin++) {
        gpio_hold_dis(pin);gpio_sleep_sel_dis(pin);gpio_set_level(pin,1);
        gpio_config_t c={.pin_bit_mask=1ULL<<pin,.mode=GPIO_MODE_OUTPUT,.pull_up_en=1};
        if(gpio_config(&c)!=ESP_OK)return ESP_FAIL;
    }
    spi_bus_config_t b={.mosi_io_num=21,.miso_io_num=22,.sclk_io_num=20,
        .quadhd_io_num=-1,.quadwp_io_num=-1,.max_transfer_sz=4096};
    esp_err_t e=spi_bus_initialize(SPI3_HOST,&b,SPI_DMA_CH_AUTO);
    if(e!=ESP_OK)return e;
    bus_initialized=true;
    spi_device_interface_config_t c={.clock_speed_hz=40000000,.mode=0,.spics_io_num=23,
        .queue_size=10,.flags=SPI_DEVICE_HALFDUPLEX};
    e=spi_bus_add_device(SPI3_HOST,&c,&spi);
    if(e!=ESP_OK)goto fail;
    spi_nand_flash_config_t n={.device_handle=spi,.gc_factor=45,
        .io_mode=SPI_NAND_IO_MODE_SIO,.flags=SPI_DEVICE_HALFDUPLEX};
    e=spi_nand_flash_init_with_layers(&n,&dev);
    if(e!=ESP_OK)goto fail;
    e=mosaico_nand_fs_geometry_pin(dev);
    if(e!=ESP_OK)goto fail;
    esp_vfs_littlefs_conf_t fs={.base_path="/nand",.blockdev=dev,
        .format_if_mount_failed=false,.grow_on_mount=false};
    e=esp_vfs_littlefs_register(&fs);
    if(e!=ESP_OK){dev=NULL;goto fail;}
    mounted=true;
    e=mkdir_ok("/nand/data");
    if(e==ESP_OK)e=mkdir_ok(MUSE_PHOTO_DIR);
    ESP_LOGI("muse.photos","photo filesystem ready: %s",esp_err_to_name(e));
    return e;
fail:
    if(dev){dev->ops->release(dev);dev=NULL;}
    if(spi){spi_bus_remove_device(spi);spi=NULL;}
    if(bus_initialized && spi_bus_free(SPI3_HOST)==ESP_OK)bus_initialized=false;
    ESP_LOGE("muse.photos","NAND mount failed without formatting: %s",esp_err_to_name(e));
    return e;
}
esp_err_t muse_photo_storage_sync(void){return mounted && dev->ops->sync?dev->ops->sync(dev):ESP_ERR_INVALID_STATE;}
