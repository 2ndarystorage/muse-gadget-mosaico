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

# Backgrounds have their own reproducible generator.
from backgrounds import build
build()
