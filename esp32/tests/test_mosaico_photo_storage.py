import subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FAKES=r'''
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <sys/stat.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL 1
#define ESP_ERR_INVALID_STATE 2
#define GPIO_MODE_OUTPUT 1
#define GPIO_NUM_NC -1
#define SPI3_HOST 3
#define SPI_DMA_CH_AUTO 1
#define SPI_DEVICE_HALFDUPLEX 1
#define SPI_NAND_IO_MODE_SIO 1
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
typedef int portMUX_TYPE;
typedef struct {bool busy;} StaticSemaphore_t;
typedef StaticSemaphore_t *SemaphoreHandle_t;
static SemaphoreHandle_t xSemaphoreCreateMutexStatic(StaticSemaphore_t *p){p->busy=false;return p;}
static int xSemaphoreTake(SemaphoreHandle_t p,unsigned ticks){(void)ticks;if(p->busy)return 0;p->busy=true;return 1;}
static void xSemaphoreGive(SemaphoreHandle_t p){assert(p->busy);p->busy=false;}
typedef struct {uint64_t pin_bit_mask;int mode,pull_up_en;} gpio_config_t;
static int gpio_hold_dis(int pin){(void)pin;return 0;}
static int gpio_sleep_sel_dis(int pin){(void)pin;return 0;}
static int gpio_set_level(int pin,int level){(void)pin;(void)level;return 0;}
static int gpio_config(const gpio_config_t *p){(void)p;return 0;}
typedef void *spi_device_handle_t;
typedef struct {int mosi_io_num,miso_io_num,sclk_io_num,quadhd_io_num,quadwp_io_num,max_transfer_sz;} spi_bus_config_t;
typedef struct {int clock_speed_hz,mode,spics_io_num,queue_size,flags;} spi_device_interface_config_t;
typedef struct blockdev *esp_blockdev_handle_t;
typedef struct {esp_err_t (*sync)(esp_blockdev_handle_t);esp_err_t (*release)(esp_blockdev_handle_t);} ops_t;
struct blockdev {const ops_t *ops;};
typedef struct {spi_device_handle_t device_handle;int gc_factor,io_mode,flags;} spi_nand_flash_config_t;
typedef struct {const char *base_path;esp_blockdev_handle_t blockdev;bool format_if_mount_failed,grow_on_mount;} esp_vfs_littlefs_conf_t;
static bool bus,device,fs;static int sync_error,unmount_error,geometry_error;static int allocated,released;
static esp_err_t sync_dev(esp_blockdev_handle_t d){assert(d);return sync_error;}
static esp_err_t release_dev(esp_blockdev_handle_t d){assert(d);released++;return 0;}
static const ops_t ops={sync_dev,release_dev};static struct blockdev block={&ops};
static esp_err_t spi_bus_initialize(int h,const spi_bus_config_t *p,int dma){assert(h==3 && p->max_transfer_sz==4096 && dma==1 && !bus);bus=true;allocated++;return 0;}
static esp_err_t spi_bus_add_device(int h,const spi_device_interface_config_t *p,spi_device_handle_t *out){(void)p;assert(h==3 && bus && !device);device=true;*out=&block;return 0;}
static esp_err_t spi_bus_remove_device(spi_device_handle_t d){assert(d && device && !fs);device=false;return 0;}
static esp_err_t spi_bus_free(int h){assert(h==3 && bus && !device);bus=false;return 0;}
static esp_err_t spi_nand_flash_init_with_layers(const spi_nand_flash_config_t *p,esp_blockdev_handle_t *out){assert(p->device_handle && device);*out=&block;return 0;}
esp_err_t mosaico_nand_fs_geometry_pin(esp_blockdev_handle_t d){assert(d);return geometry_error;}
static esp_err_t esp_vfs_littlefs_register(const esp_vfs_littlefs_conf_t *p){assert(!p->format_if_mount_failed && !p->grow_on_mount && !fs);fs=true;return 0;}
static esp_err_t esp_vfs_littlefs_unregister_blockdev(esp_blockdev_handle_t d){assert(fs);if(unmount_error)return unmount_error;fs=false;return release_dev(d);}
static int fake_mkdir(const char *path,mode_t mode){(void)path;(void)mode;assert(fs);return 0;}
#define mkdir fake_mkdir
'''
HARNESS=r'''
#include "SOURCE"
int main(void){
 for(int i=0;i<6;i++){
  assert(muse_photo_storage_lock(1));
  assert(!muse_photo_storage_lock(1)); /* capture must wait for storage */
  assert(muse_photo_storage_mount()==0 && bus && fs);
  assert(muse_photo_storage_idle()==0 && !bus && !fs && !device);
  muse_photo_storage_unlock();
  assert(muse_photo_storage_lock(1)); /* next capture can own DMA */
  assert(muse_photo_storage_idle()==0 && !bus);
  muse_photo_storage_unlock();
 }
 assert(allocated==6 && released==6);
 assert(muse_photo_storage_lock(1));assert(muse_photo_storage_mount()==0);
 sync_error=1;assert(muse_photo_storage_idle()==1 && bus && fs);
 sync_error=0;unmount_error=1;assert(muse_photo_storage_idle()==1 && bus && fs);
 unmount_error=0;assert(muse_photo_storage_idle()==0 && !bus && !fs);
 muse_photo_storage_unlock();
 assert(muse_photo_storage_lock(1));geometry_error=1;
 assert(muse_photo_storage_mount()==1 && !bus && !device && !fs);
 geometry_error=0;assert(muse_photo_storage_mount()==0);
 assert(muse_photo_storage_idle()==0 && !bus);muse_photo_storage_unlock();
 return 0;
}
'''
class StorageLeaseTest(unittest.TestCase):
 def test_dma_released_between_captures_and_errors_retry_safely(self):
  with tempfile.TemporaryDirectory() as tmp:
   d=Path(tmp);(d/'fakes.h').write_text(FAKES)
   for name in ['esp_err.h','driver/gpio.h','driver/spi_master.h','esp_blockdev.h','esp_littlefs.h','spi_nand_flash.h','esp_log.h','freertos/FreeRTOS.h','freertos/semphr.h']:
    p=d/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('#include "fakes.h"\n')
   (d/'run.c').write_text(HARNESS.replace('SOURCE',str(ROOT/'components/muse_photo_storage/photo_storage.c')))
   p=subprocess.run(['cc','-std=gnu11','-Wall','-Wextra','-Werror','-I'+str(d),'-I'+str(ROOT/'components/muse_photo_storage/include'),str(d/'run.c'),'-o',str(d/'run')],capture_output=True,text=True)
   self.assertEqual(p.returncode,0,p.stderr)
   p=subprocess.run([str(d/'run')],capture_output=True,text=True);self.assertEqual(p.returncode,0,p.stderr)
if __name__=='__main__':unittest.main()
