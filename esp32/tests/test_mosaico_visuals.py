import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
ASSETS=ROOT/'components/muse/kinako'


class VisualsTest(unittest.TestCase):
    def test_asset_format_preserves_transparent_pixels(self):
        data=(ASSETS/'kinako.indexed').read_bytes()
        stride=512+192*192
        self.assertEqual(len(data),42*stride)
        for i in range(42):
            pixels=data[i*stride+512:(i+1)*stride]
            self.assertIn(0,pixels)
            self.assertTrue(any(pixels))
        bg=(ASSETS/'backgrounds.indexed').read_bytes()
        self.assertEqual(len(bg),9*(512+120*120))

    def test_renderer_selection_transparency_and_timing(self):
        src=ASSETS/'muse_pixel.c'
        program=r'''
#include <assert.h>
#include <string.h>
#include "RENDERER"
static int glasses, theme,scene_choice;
int muse_settings_visual_scene(void){return scene_choice;}
int muse_settings_visual_glasses(void) {return glasses;}
int muse_settings_visual_background(void) {return theme;}
const kinako_frame_t kinako_frames[42]={
 [1]={.palette={[1]=1234},.pixels={[0]=1}},
 [21]={.palette={[1]=4321},.pixels={[0]=1}}
};
const scene_frame_t kinako_scenes[3]={{.palette={[1]=1000},.pixels={[0]=1}},{.palette={[1]=2000},.pixels={[0]=1}},{.palette={[1]=3000},.pixels={[0]=1}}};
const background_frame_t kinako_backgrounds[9]={
 {.palette={100}},{.palette={200}},{.palette={300}},
 [8]={.palette={900}}
};
int main(void) {
 muse_pose_t p={.mode=MUSE_MODE_IDLE};uint16_t out[480];
 muse_pixel_set_size(480);muse_pixel_render(&p);
 muse_pixel_scale(out,480,0,479,0,0);
 assert(out[0]==1234 && out[479]==100);
 glasses=1;p.t=1000;muse_pixel_render(&p);
 assert(frame==&kinako_frames[21]);
 muse_pixel_scale(out,480,0,479,0,0);
 assert(out[0]==4321 && out[479]==100);
 theme=2;muse_pixel_render(&p);muse_pixel_scale(out,480,0,479,0,0);
 assert(out[0]==4321 && out[479]==300);
 theme=8;muse_pixel_render(&p);muse_pixel_scale(out,480,0,479,0,0);
 assert(out[479]==900);
 p.mode_t=23.99f;muse_pixel_render(&p);assert(frame==&kinako_frames[21]);
 p.mode_t=24;muse_pixel_render(&p);assert(frame==&kinako_frames[24]);
 for(int g=0;g<9;g++)for(int m=0;m<MUSE_MODE_COUNT;m++)for(int t=0;t<300;t++) {
  glasses=g;p.mode=m;p.mode_t=t;p.t=t;muse_pixel_render(&p);
  int base=(g==1 || g==7)?20:0;
  assert(frame>=kinako_frames+1+base && frame<=kinako_frames+20+base);
 }
 uint16_t legacy[192*192],plain[192*192];
 muse_pixel_set_size(192);p.mode=MUSE_MODE_IDLE;p.mode_t=0;
 for(int old=7;old<=8;old++) {
  glasses=old;muse_pixel_render(&p);muse_pixel_scale(legacy,192,0,191,0,191);
  glasses=old==7?1:0;muse_pixel_render(&p);muse_pixel_scale(plain,192,0,191,0,191);
  assert(memcmp(legacy,plain,sizeof(plain))==0);
 }
 for(int n=1;n<=3;n++) {
  scene_choice=n;muse_pixel_render(&p);muse_pixel_scale(out,192,0,191,0,0);assert(out[0]==n*1000);
 }
 scene_choice=4;p.t=0;muse_pixel_render(&p);muse_pixel_scale(out,192,0,191,0,0);assert(out[0]==1000);
 p.t=24;muse_pixel_render(&p);muse_pixel_scale(out,192,0,191,0,0);assert(out[0]==2000);
 p.t=48;muse_pixel_render(&p);muse_pixel_scale(out,192,0,191,0,0);assert(out[0]==3000);
 return 0;
}
'''.replace('RENDERER',str(src))
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp)
            (d/'esp_err.h').write_text('typedef int esp_err_t;\n')
            (d/'sdkconfig.h').write_text('#define CONFIG_MUSE_BOARD_ESP_MOSAICO 1\n')
            (d/'test.c').write_text(program)
            built=subprocess.run(['clang','-I'+str(d),'-I'+str(ASSETS.parent),'-fsanitize=address,undefined',str(d/'test.c'),'-o',str(d/'run')],capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stderr)
            subprocess.run([str(d/'run')],check=True,capture_output=True,timeout=10)


if __name__=='__main__': unittest.main()
