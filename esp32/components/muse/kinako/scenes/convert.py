"""Fit supplied scenes without cropping; preserve originals and their text/watermarks."""
from pathlib import Path
import struct
from PIL import Image,ImageOps
ROOT=Path(__file__).resolve().parent
out=bytearray()
for name in ['laptop.jpg','wide-glasses.webp','night-city.png']:
 im=ImageOps.exif_transpose(Image.open(ROOT/name)).convert('RGB')
 im=ImageOps.pad(im,(320,320),method=Image.Resampling.LANCZOS,color=(0,0,0))
 indexed=im.quantize(colors=256,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.FLOYDSTEINBERG)
 pal=indexed.getpalette()
 for i in range(256):
  r,g,b=pal[3*i:3*i+3];out.extend(struct.pack('<H',(r>>3)<<11|(g>>2)<<5|(b>>3)))
 out.extend(indexed.tobytes())
(ROOT/'scenes.indexed').write_bytes(out)
print('Converted 3 supplied scenes:',len(out),'bytes')
