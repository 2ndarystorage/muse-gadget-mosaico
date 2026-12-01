"""Convert the original RGBA stickers to square little-endian RGB565 frames."""
from array import array
from pathlib import Path
import sys
from PIL import Image, ImageOps, ImageDraw

root = Path(__file__).resolve().parent
names = ["main", *(f"{i:02}" for i in range(1, 41)), "tab"]
with (root / "kinako.indexed").open("wb") as out:
    for name in names:
        with Image.open(root / "originals" / (name + ".png")) as source:
            rgba = source.convert("RGBA")
            bounds = rgba.getchannel("A").getbbox()
            stamp = ImageOps.contain(rgba.crop(bounds) if bounds else rgba, (192, 192), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (192, 192))
        canvas.paste(stamp, ((192-stamp.width)//2, (192-stamp.height)//2))
        indexed = canvas.convert("RGB").quantize(colors=255, method=Image.Quantize.MEDIANCUT)
        palette = indexed.getpalette()
        palette = [0, 0, 0] + palette[:765]
        palette += [0] * (768 - len(palette))
        pixels = array("H", (((palette[i]>>3)<<11) | ((palette[i+1]>>2)<<5) | (palette[i+2]>>3) for i in range(0, 768, 3)))
        if sys.byteorder != "little":
            pixels.byteswap()
        out.write(pixels.tobytes())
        out.write(bytes(index + 1 if alpha >= 128 else 0
                        for index, alpha in zip(indexed.tobytes(), canvas.getchannel("A").tobytes())))

# Small indexed landscape images keep the three backgrounds within the app slot.
with (root / "backgrounds.indexed").open("wb") as out:
    for theme in range(3):
        im = Image.new("RGB", (120, 120)); draw = ImageDraw.Draw(im)
        top, bottom = [((64, 46, 95), (243, 161, 99)),
                       ((11, 22, 55), (58, 86, 119)),
                       ((46, 91, 99), (154, 194, 160))][theme]
        for y in range(120):
            draw.line((0, y, 119, y), fill=tuple(a+(b-a)*y//119 for a,b in zip(top,bottom)))
        if theme == 1:
            for x,y in [(8,13),(32,24),(55,9),(81,31),(106,17),(21,47),(69,39)]:
                draw.point((x,y), fill=(210,222,236))
            draw.ellipse((83,14,99,30),fill=(233,226,190))
        else:
            draw.ellipse((18,23,42,47),fill=(255,211,150) if theme==0 else (231,234,188))
        draw.polygon([(0,91),(22,66),(47,84),(73,62),(104,88),(120,77),(120,120),(0,120)],
                     fill=[(87,68,107),(28,45,76),(45,99,92)][theme])
        draw.polygon([(0,106),(30,90),(58,108),(92,83),(120,101),(120,120),(0,120)],
                     fill=[(54,50,79),(17,31,55),(28,70,64)][theme])
        indexed=im.quantize(colors=256); palette=indexed.getpalette()
        palette += [0] * (768 - len(palette))
        pixels=array("H", (((palette[i]>>3)<<11)|((palette[i+1]>>2)<<5)|(palette[i+2]>>3)
                           for i in range(0,768,3)))
        if sys.byteorder != "little": pixels.byteswap()
        out.write(pixels.tobytes()); out.write(indexed.tobytes())
