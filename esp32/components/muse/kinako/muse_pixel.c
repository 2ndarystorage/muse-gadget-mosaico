#include "muse_pixel.h"
#include "muse_settings.h"
#include "accessories.h"

enum { EDGE = 192, MAX_SIZE = 512 };
typedef struct {
    uint16_t palette[256];
    uint8_t pixels[EDGE * EDGE];
} kinako_frame_t;
extern const kinako_frame_t kinako_frames[];
static const kinako_frame_t *frame = &kinako_frames[0];
static uint16_t map[MAX_SIZE];
static int size;
typedef struct {uint16_t palette[256];uint8_t pixels[320*320];} scene_frame_t;
extern const scene_frame_t kinako_scenes[];
static unsigned scene;

static unsigned outfit, pose_id;
static uint16_t lens_palette[256];
typedef struct {
    uint16_t palette[256];
    uint8_t pixels[120 * 120];
} background_frame_t;
extern const background_frame_t kinako_backgrounds[];
static const background_frame_t *background = &kinako_backgrounds[0];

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
    scene=(unsigned)muse_settings_visual_scene();
    if(scene==4)scene=1+(unsigned)(pose->t/24.0f)%3;
    if(scene>3)scene=0;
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

    background = &kinako_backgrounds[muse_settings_visual_background()];
    frame = &kinako_frames[id];
    if(outfit>=2 && outfit<=6) {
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
}

void muse_pixel_scale(uint16_t *dst, int stride, int x0, int x1, int y0, int y1)
{
    if(scene) {
        const scene_frame_t *f=&kinako_scenes[scene-1];
        for(int y=y0;y<=y1;y++,dst+=stride)for(int x=x0;x<=x1;x++)
            dst[x-x0]=f->palette[f->pixels[(y*320/size)*320+x*320/size]];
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
