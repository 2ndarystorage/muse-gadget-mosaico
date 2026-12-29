#include "muse_pixel.h"
#include "muse_settings.h"
#include "accessories.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "zlib.h"

enum { EDGE = 192, MAX_SIZE = 512 };
typedef struct {
    uint16_t palette[256];
    uint8_t pixels[EDGE * EDGE];
} kinako_frame_t;
typedef struct {
    uint16_t palette[256];
    uint8_t pixels[320 * 320];
} scene_frame_t;
typedef struct {
    uint16_t palette[256];
    uint8_t pixels[120 * 120];
} background_frame_t;

extern const uint32_t kinako_frames[], kinako_backgrounds[], kinako_scenes[];
extern const uint8_t _binary_kinako_frames_end[], _binary_kinako_backgrounds_end[];
extern const uint8_t _binary_kinako_scenes_end[];
typedef struct {
    const uint32_t *data;
    const uint8_t *end;
    size_t record_size;
    const char *name;
    void *buffer;
    int index;
    int64_t max_decode_us;
} image_cache_t;

static image_cache_t frames = {
    kinako_frames, _binary_kinako_frames_end, sizeof(kinako_frame_t), "pose", NULL, -1, 0
};
static image_cache_t backgrounds = {
    kinako_backgrounds, _binary_kinako_backgrounds_end, sizeof(background_frame_t), "background", NULL, -1, 0
};
static image_cache_t scenes = {
    kinako_scenes, _binary_kinako_scenes_end, sizeof(scene_frame_t), "scene", NULL, -1, 0
};

static const kinako_frame_t *frame;
static const background_frame_t *background;
static const scene_frame_t *scene_frame;
static uint16_t map[MAX_SIZE];
static int size;
static unsigned outfit, pose_id;
static uint16_t lens_palette[256];

static voidpf inflate_alloc(voidpf opaque, uInt items, uInt size)
{
    (void)opaque;
    return heap_caps_calloc(items, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

static void inflate_free(voidpf opaque, voidpf address)
{
    (void)opaque;
    heap_caps_free(address);
}

/* Decode only on a selection change; row drawing reads the cached pixels. */
static const void *load_image(image_cache_t *cache, unsigned index)
{
    if (cache->index >= 0 && (unsigned)cache->index == index) return cache->buffer;
    const uint8_t *start = (const uint8_t *)cache->data;
    size_t length = (uintptr_t)cache->end - (uintptr_t)start;
    if (length < 8) return NULL;
    uint32_t count = cache->data[0];
    if (count > length / 4 - 2 || index >= count) return NULL;
    uint32_t from = cache->data[index + 1], to = cache->data[index + 2];
    if (from < (count + 2) * 4 || to <= from || to > length) return NULL;
    if (!cache->buffer) {
        cache->buffer = heap_caps_malloc(cache->record_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!cache->buffer) return NULL;
    }
    cache->index = -1;
    int64_t started = esp_timer_get_time();
    z_stream stream = {
        .next_in = (Bytef *)(start + from),
        .avail_in = to - from,
        .next_out = cache->buffer,
        .avail_out = cache->record_size,
        .zalloc = inflate_alloc,
        .zfree = inflate_free,
    };
    if (inflateInit(&stream) != Z_OK) return NULL;
    int result = inflate(&stream, Z_FINISH);
    inflateEnd(&stream);
    if (result != Z_STREAM_END || stream.total_out != cache->record_size || stream.avail_in != 0)
        return NULL;
    int64_t elapsed = esp_timer_get_time() - started;
    if (elapsed > cache->max_decode_us) {
        cache->max_decode_us = elapsed;
        ESP_LOGI("kinako_assets", "%s decode max: %lld us", cache->name, (long long)elapsed);
    }
    cache->index = index;
    return cache->buffer;
}
static const struct {
    unsigned count;
    uint8_t poses[6];
    uint32_t accent;
} states[MUSE_MODE_COUNT] = {
    [MUSE_MODE_BOOT] = {1, {1}, 0xffe9bb},
    [MUSE_MODE_IDLE] = {6, {1, 4, 6, 10, 11, 15}, 0xffcc85},
    [MUSE_MODE_LISTENING] = {3, {14, 7, 16}, 0x80d8ff},
    [MUSE_MODE_THINKING] = {2, {19, 17}, 0xd9a6ff},
    [MUSE_MODE_SPEAKING] = {6, {18, 8, 3, 12, 13, 5}, 0x88efbf},
    [MUSE_MODE_ERROR] = {2, {2, 20}, 0xff9292},
    [MUSE_MODE_OFF] = {1, {9}, 0xbab0ec},
};

uint32_t muse_pixel_accent(muse_mode_t mode)
{
    return states[(unsigned)mode < MUSE_MODE_COUNT ? mode : MUSE_MODE_IDLE].accent;
}

void muse_pixel_render(const muse_pose_t *pose)
{
    unsigned scene=(unsigned)muse_settings_visual_scene();
    if(scene==4)scene=1+(unsigned)(pose->t/24.0f)%3;
    scene_frame = scene >= 1 && scene <= 3 ? load_image(&scenes, scene - 1) : NULL;
    if (scene_frame) return;
    muse_mode_t mode = pose->mode;
    if ((unsigned)mode >= MUSE_MODE_COUNT) mode = MUSE_MODE_IDLE;
    unsigned phase = (unsigned)(pose->mode_t / 24.0f);
    unsigned id = states[mode].poses[phase % states[mode].count];
    if (mode == MUSE_MODE_BOOT) id = 1;
    else {
        if (mode == MUSE_MODE_THINKING && pose->working) id = 17;
        if (mode == MUSE_MODE_IDLE && pose->happy > 0.2f) id = 5;
    }
    pose_id=id;
    outfit=(unsigned)muse_settings_visual_glasses();
    if(outfit>=7)outfit=outfit==7?1:0;
    if(outfit>=MUSE_VISUAL_GLASSES_COUNT)outfit=0;
    id+=20*(outfit==1 || outfit==7);

    background = load_image(&backgrounds, muse_settings_visual_background());
    frame = load_image(&frames, id);
    if(frame && outfit>=2 && outfit<=6) {
        static const unsigned char colors[5][3]={{48,132,226},{45,176,107},{149,84,208},{228,81,153},{164,198,213}};
        for(unsigned i=0;i<256;i++) {
            uint16_t c=frame->palette[i];lens_palette[i]=c;
            if(kinako_lens_masks[pose_id][i]) {
                unsigned shade=((c>>11)&31)*255/31;
                unsigned r=colors[outfit-2][0]*shade/255,g=colors[outfit-2][1]*shade/255,b=colors[outfit-2][2]*shade/255;
                lens_palette[i]=((r>>3)<<11)|((g>>2)<<5)|(b>>3);
            }
        }
    }
}

void muse_pixel_set_size(int px)
{
    size = px < 1 ? 1 : (px > MAX_SIZE ? MAX_SIZE : px);
    for (int i = 0; i < size; ++i) map[i] = i * EDGE / size;
    if (!frame && !scene_frame) {
        frame = load_image(&frames, 0);
        background = load_image(&backgrounds, 0);
    }
}

void muse_pixel_scale(uint16_t *dst, int stride, int x0, int x1, int y0, int y1)
{
    if(scene_frame) {
        const scene_frame_t *f=scene_frame;
        for(int y=y0;y<=y1;y++,dst+=stride)for(int x=x0;x<=x1;x++)
            dst[x-x0]=f->palette[f->pixels[(y*320/size)*320+x*320/size]];
        return;
    }
    if (!frame || !background) {
        for (int y = y0; y <= y1; ++y, dst += stride)
            for (int x = x0; x <= x1; ++x) dst[x - x0] = 0;
        return;
    }
    for (int y = y0; y <= y1; ++y, dst += stride) {
        const uint8_t *row = frame->pixels + map[y] * EDGE;
        const uint8_t *bg = background->pixels + (y * 120 / size) * 120;
        for (int x = x0; x <= x1; ++x) {
            unsigned index = row[map[x]];
            unsigned point=map[y]*EDGE+map[x];
            bool lens=(kinako_lens_pixels[pose_id][point/8]>>(point%8))&1;
            uint16_t color=index ? (outfit>=2 && outfit<=6 && lens?lens_palette[index]:frame->palette[index]) : background->palette[bg[x*120/size]];
            dst[x-x0]=color;
        }
    }
}
