#include "xiao_sense_camera.h"
#include <stdatomic.h>
#include <stdlib.h>
#include "esp_camera.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/base64.h"

static atomic_flag busy = ATOMIC_FLAG_INIT;
static const char *TAG = "link.xiao_camera";

static bool capture_size(char **jpeg_base64, const char **error, framesize_t frame_size)
{
    if (!jpeg_base64 || !error) return false;
    *jpeg_base64 = NULL;
    *error = NULL;
    if (atomic_flag_test_and_set(&busy)) {
        *error = "camera busy";
        return false;
    }
    const camera_config_t cfg = {
        .pin_pwdn = -1, .pin_reset = -1, .pin_xclk = 10,
        .pin_sccb_sda = 40, .pin_sccb_scl = 39,
        .pin_d7 = 48, .pin_d6 = 11, .pin_d5 = 12, .pin_d4 = 14,
        .pin_d3 = 16, .pin_d2 = 18, .pin_d1 = 17, .pin_d0 = 15,
        .pin_vsync = 38, .pin_href = 47, .pin_pclk = 13,
        .xclk_freq_hz = 20000000, .ledc_timer = LEDC_TIMER_0,
        .ledc_channel = LEDC_CHANNEL_0, .pixel_format = PIXFORMAT_JPEG,
        .frame_size = frame_size, .jpeg_quality = 12,
        // Bound DMA descriptors; a full UXGA default consumes scarce internal RAM.
        .jpeg_buffer_size = frame_size == FRAMESIZE_UXGA ? 160 * 1024 : 0,
        .fb_count = 1, .fb_location = CAMERA_FB_IN_PSRAM,
        .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
    };
    esp_err_t err = esp_camera_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "camera init failed: %s", esp_err_to_name(err));
        *error = "camera initialization failed";
        atomic_flag_clear(&busy);
        return false;
    }
    sensor_t *sensor = esp_camera_sensor_get();
    if (!sensor || !sensor->set_vflip) {
        *error = "camera orientation unsupported";
        esp_camera_deinit();atomic_flag_clear(&busy);return false;
    }
    // Invert the sensor's default vertical orientation for this mounting.
    int vflip = !sensor->status.vflip;
    if (sensor->set_vflip(sensor, vflip) != 0) {
        *error = "camera vertical flip failed";
        esp_camera_deinit();atomic_flag_clear(&busy);return false;
    }
    ESP_LOGI(TAG, "camera sensor PID 0x%04x, vflip=%d hmirror=%d", sensor->id.PID, vflip, sensor->status.hmirror);
    // Discard the first frame to let the sensor start automatic exposure.
    camera_fb_t *frame = esp_camera_fb_get();
    if (frame) esp_camera_fb_return(frame);
    vTaskDelay(pdMS_TO_TICKS(200));
    frame = esp_camera_fb_get();
    bool ok = false;
    if (!frame || frame->format != PIXFORMAT_JPEG || frame->len < 4) {
        *error = "camera returned no JPEG frame";
    } else {
        size_t size = 4 * ((frame->len + 2) / 3) + 1, written = 0;
        char *encoded = malloc(size);
        if (encoded && mbedtls_base64_encode((unsigned char *)encoded, size, &written,
                                              frame->buf, frame->len) == 0) {
            encoded[written] = '\0';
            *jpeg_base64 = encoded;
            ESP_LOGI(TAG, "captured %ux%u JPEG, %u bytes", (unsigned)frame->width,
                     (unsigned)frame->height, (unsigned)frame->len);
            ok = true;
        } else {
            free(encoded);
            *error = "camera encoding failed";
        }
    }
    if (frame) esp_camera_fb_return(frame);
    esp_camera_deinit();
    atomic_flag_clear(&busy);
    return ok;
}

bool xiao_sense_camera_capture(char **image, const char **error) { return xiao_sense_camera_capture_reader(image,error); }
bool xiao_sense_camera_capture_reader(char **image, const char **error) { return capture_size(image,error,FRAMESIZE_UXGA); }
