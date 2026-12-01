"""Build nine compact backgrounds; preserve the original three selections."""
from array import array
from pathlib import Path
import sys
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent
NAMES = ('夕焼け', '星空', '森', '青空', '海', '桜', '雪山', '街の夜景', 'オーロラ')
COLORS = (
 ((64,46,95),(243,161,99)), ((11,22,55),(58,86,119)),
 ((46,91,99),(154,194,160)), ((63,143,218),(202,234,249)),
 ((45,148,197),(198,238,237)), ((140,169,204),(251,214,228)),
 ((75,112,157),(213,230,241)), ((18,20,51),(106,67,108)),
 ((7,20,45),(27,77,91)),
)

def render(theme):
    im=Image.new('RGB',(120,120)); d=ImageDraw.Draw(im)
    top,bottom=COLORS[theme]
    for y in range(120):
        d.line((0,y,119,y),fill=tuple(a+(b-a)*y//119 for a,b in zip(top,bottom)))
    if theme < 3:
        if theme == 1:
            for x,y in [(8,13),(32,24),(55,9),(81,31),(106,17),(21,47),(69,39)]: d.point((x,y), fill=(210,222,236))
            d.ellipse((83,14,99,30),fill=(233,226,190))
        else: d.ellipse((18,23,42,47),fill=(255,211,150) if theme==0 else (231,234,188))
        d.polygon([(0,91),(22,66),(47,84),(73,62),(104,88),(120,77),(120,120),(0,120)],fill=[(87,68,107),(28,45,76),(45,99,92)][theme])
        d.polygon([(0,106),(30,90),(58,108),(92,83),(120,101),(120,120),(0,120)],fill=[(54,50,79),(17,31,55),(28,70,64)][theme])
    elif theme in (3,4):
        d.ellipse((85,15,104,34),fill=(255,236,174))
        for x,y in [(-8,24),(31,13),(70,43)]:
            d.ellipse((x,y,x+30,y+9),fill=(239,249,252)); d.ellipse((x+8,y-5,x+22,y+9),fill=(239,249,252))
        if theme==3:
            d.polygon([(0,96),(33,77),(66,90),(95,71),(120,82),(120,120),(0,120)],fill=(92,164,131))
            d.polygon([(0,111),(41,97),(81,109),(120,93),(120,120),(0,120)],fill=(57,129,103))
        else:
            d.rectangle((0,76,120,120),fill=(28,126,166))
            for y in (83,94,108):
                for x in range(-10,120,25): d.arc((x,y,x+30,y+6),0,160,fill=(151,220,226))
            d.polygon([(0,116),(32,109),(76,113),(120,103),(120,120),(0,120)],fill=(228,208,166))
    elif theme==5:
        d.polygon([(0,102),(40,90),(80,100),(120,88),(120,120),(0,120)],fill=(143,166,143))
        for side in (0,1):
            x=7 if side==0 else 111
            d.line((x,120,x,45),fill=(102,73,83),width=4)
            d.line((x,74,27 if side==0 else 90,36),fill=(102,73,83),width=3)
            for cx,cy,r in [(x,36,19),(x+(-9 if side else 9),54,20),(25 if side==0 else 94,29,19)]:
                d.ellipse((cx-r,cy-r,cx+r,cy+r),fill=(246,181,208))
                d.ellipse((cx-r+5,cy-r+2,cx+8,cy+7),fill=(255,214,229))
        for x,y in [(33,69),(87,75),(16,94),(108,88),(72,20)]: d.ellipse((x,y,x+2,y+3),fill=(255,218,234))
    elif theme==6:
        d.ellipse((87,15,101,29),fill=(243,237,207))
        d.polygon([(0,100),(31,47),(56,82),(82,36),(120,92),(120,120),(0,120)],fill=(104,133,158))
        d.polygon([(20,66),(31,47),(43,64),(33,60),(28,67)],fill=(239,247,251))
        d.polygon([(65,59),(82,36),(101,62),(87,55),(78,61)],fill=(239,247,251))
        d.polygon([(0,105),(32,96),(81,107),(120,94),(120,120),(0,120)],fill=(220,234,241))
        for x in (8,18,103,115): d.polygon([(x,88),(x-6,108),(x+6,108)],fill=(48,86,99))
    elif theme==7:
        d.ellipse((84,15,99,30),fill=(245,220,179))
        for i,(x,h) in enumerate([(0,42),(12,55),(28,34),(43,66),(58,48),(76,58),(92,37),(107,52)]):
            d.rectangle((x,120-h,x+11,120),fill=(27+i%3*7,30,57+i%2*9))
            for wx in range(x+3,x+10,5):
                for wy in range(124-h,116,9):
                    if (wx+wy)%3: d.rectangle((wx,wy,wx+1,wy+3),fill=(235,191,123))
    else:
        import math
        for band in range(3):
            points=[(x,22+band*11+int(12*math.sin(x/29+band))) for x in range(120)]
            for offset in range(9):
                color=(36+offset*4,109+offset*9,126+band*26)
                d.line([(x,y+offset) for x,y in points],fill=color,width=1)
        for x,y in [(8,13),(32,9),(64,6),(98,19),(19,58),(108,60)]: d.point((x,y),fill=(222,237,239))
        d.polygon([(0,109),(22,86),(47,101),(73,85),(104,108),(120,93),(120,120),(0,120)],fill=(15,35,54))
    return im


def build():
    previews=[]
    with (ROOT/'backgrounds.indexed').open('wb') as out:
        for theme in range(len(NAMES)):
            im=render(theme); previews.append(im)
            indexed=im.quantize(colors=256); palette=indexed.getpalette(); palette += [0]*(768-len(palette))
            pixels=array('H', (((palette[i]>>3)<<11)|((palette[i+1]>>2)<<5)|(palette[i+2]>>3) for i in range(0,768,3)))
            if sys.byteorder!='little': pixels.byteswap()
            out.write(pixels.tobytes()); out.write(indexed.tobytes())
    return previews

if __name__=='__main__': build()
