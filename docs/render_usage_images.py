#!/usr/bin/env python3
"""Render README instruction diagrams (not device screenshots).
Requires Pillow and a Japanese font; pass --font on other operating systems.
"""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont

parser=argparse.ArgumentParser()
parser.add_argument('--font',type=Path)
args=parser.parse_args()
candidates=[args.font,Path('/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc'),Path('/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc')]
FONT=next((p for p in candidates if p and p.is_file()),None)
if FONT is None: parser.error('Use --font with an installed Japanese TTF/OTF/TTC font.')
OUT=Path(__file__).parent/'images';OUT.mkdir(exist_ok=True)
INK='#15243B';MUTED='#56667B';BLUE='#1764BE';ORANGE='#F09A42';BG='#F1F5FA';DARK='#122238'

def font(n):return ImageFont.truetype(str(FONT),n)
def text(d,xy,s,n=24,c=INK):d.text(xy,s,font=font(n),fill=c,anchor='lt')
def box(d,xy,fill='white',outline=None,r=18,width=2):d.rounded_rectangle(xy,r,fill,outline,width)
def arrow(d,x,y):d.line((x,y,x+27,y),fill=BLUE,width=5);d.polygon([(x+27,y),(x+15,y-9),(x+15,y+9)],fill=BLUE)
def label(d,xy,s,n=22,fill=DARK):
 x,y,w,h=xy;box(d,(x,y,x+w,y+h),fill,r=9)
 b=d.textbbox((0,0),s,font=font(n));text(d,(x+(w-b[2])/2,y+(h-(b[3]-b[1]))/2),s,n,'white')
def base(title,subtitle,h=780):
 im=Image.new('RGB',(1280,h),BG);d=ImageDraw.Draw(im)
 text(d,(48,35),title,38);text(d,(48,92),subtitle,21,MUTED)
 return im,d

def folder(d,x,y,color='white'):
 d.rectangle((x,y+6,x+34,y+27),fill=color);d.rectangle((x+2,y,x+15,y+8),fill=color)
def photo(d,x,y,w,h):
 box(d,(x,y,x+w,y+h),'#D8E8F5',r=10)
 d.ellipse((x+w-65,y+18,x+w-35,y+48),fill='#F1B856')
 d.polygon([(x+8,y+h-8),(x+w*.36,y+h*.40),(x+w*.65,y+h-8)],fill='#73A795')
 d.polygon([(x+w*.40,y+h-8),(x+w*.71,y+h*.30),(x+w-8,y+h-8)],fill='#527F9A')

im,d=base('ホーム画面の使い方','v2.2.2｜操作位置の説明図です。実機のスクリーンショットではありません。')
x,y=64,150
box(d,(x-10,y-10,x+490,y+490),DARK,r=32)
box(d,(x+14,y+18,x+466,y+322),'#233A52',r=18)
label(d,(x+22,y+26,90,25),'v2.2.2',14)
text(d,(x+110,y+115),'キャラクターと背景',28,'white')
text(d,(x+138,y+165),'会話の返答を字幕で表示',19,'#C2D5E6')
label(d,(x+12,y+350,80,52),'カメラ',18)
label(d,(x+104,y+350,104,52),'表示画像',18)
label(d,(x+12,y+414,56,52),'背景',16)
box(d,(x+80,y+414,x+136,y+466),DARK,r=8)
for a in [x+87,x+111]:d.rounded_rectangle((a,y+431,a+17,y+444),4,fill=ORANGE)
d.line((x+104,y+436,x+111,y+436),fill='white',width=2)
label(d,(x+148,y+414,80,52),'ニュース',16)
box(d,(x+240,y+414,x+296,y+466),DARK,r=8);folder(d,x+251,y+427)
# Number tags sit above their corresponding controls.
for n,px,py in [(1,52,337),(2,40,401),(3,108,401),(4,188,401),(5,268,401)]:
 d.ellipse((x+px-13,y+py-13,x+px+13,y+py+13),fill=BLUE)
 text(d,(x+px-6,y+py-9),str(n),17,'white')
items=[('カメラ','1枚撮影して、写ったものをAIが説明'),('背景','タップするたびに背景を変更'),('サングラス','次の色へ変更。全7種類'),('ニュース','10項目のメニューから種類を選ぶ'),('画像フォルダ','保存した写真を新しい順に確認')]
for i,(title,body) in enumerate(items):
 yy=158+i*91;d.ellipse((620,yy,658,yy+38),fill=BLUE);text(d,(632,yy+6),str(i+1),22,'white')
 text(d,(677,yy+1),title,28);text(d,(677,yy+43),body,22,MUTED)
text(d,(65,662),'表示画像：追加画像3枚・24秒ごとの自動切り替え',23)
text(d,(65,704),'設定を開く：ホーム画面を左へスワイプ',24)
text(d,(65,748),'会話：AIボタンを押して話し、離す ／ 設定済みなら「Hey Muse」でも開始',22,MUTED)
im.save(OUT/'home-controls.png')

im,d=base('MacからUSBで初期設定','通常起動したMosaicoへ設定を送ります。キーはこの説明図には含まれません。',850)
for i,(title,body) in enumerate([('USBでつなぐ','AIボタンを押さず、キャラクター画面で起動'),('設定画面を開く','「MosaicoをUSBでセットアップ.command」を開く'),('入力して保存','必要な項目だけ入力し「設定をUSBで保存」')]):
 yy=165+i*183;box(d,(45,yy,595,yy+153))
 d.ellipse((65,yy+20,109,yy+64),fill=BLUE);text(d,(79,yy+27),str(i+1),25,'white')
 text(d,(125,yy+24),title,29)
 # Keep long filenames readable on their own line.
 if i==1:
  text(d,(67,yy+82),'MosaicoをUSBでセットアップ.command',21,MUTED)
 else:text(d,(67,yy+83),body,21,MUTED)
box(d,(635,155,1235,739),'white',r=20)
box(d,(635,155,1235,201),DARK,r=16);text(d,(658,168),'USBセットアップ（画面項目の説明図）',21,'white')
rows=[('Wi-Fi','SSIDとWi-Fiパスワード'),('会話AI / 読み上げ','Muse または ChatGPT / Googleなど'),('ChatGPTの会話モデル','gpt-4.1-mini'),('Muse SDKトークン','発行済みのトークンを入力'),('OpenAI APIキー / Google Cloud TTS APIキー','使うサービスのキーを入力')]
for i,(a,b) in enumerate(rows):
 yy=222+i*84;text(d,(659,yy),a,20)
 box(d,(658,yy+30,1210,yy+67),'#EDF2F8',r=7);text(d,(672,yy+39),b,18,MUTED)
label(d,(659,666,552,48),'設定をUSBで保存',24,BLUE)
text(d,(49,777),'APIキー欄とモデル名欄は別です。空欄のキーは変更しません。',23)
text(d,(49,815),'SDKトークンを変更すると本体が再起動します。キャラクター画面に戻るまで待ちます。',20,MUTED)
im.save(OUT/'usb-setup.png')

im,d=base('撮影した写真を保存・確認する','説明図です。写真の縦横比を保って表示します。',760)
for i,title in enumerate(['① カメラをタップ','② 写真を10秒間表示','③ フォルダで写真を見る']):
 xx=40+i*418;box(d,(xx,153,xx+364,604),'white',r=20)
 text(d,(xx+19,175),title,26)
 if i==0:
  box(d,(xx+42,240,xx+322,421),'#233A52',r=16)
  text(d,(xx+76,306),'撮影・AIへ画像送信',21,'white')
  label(d,(xx+106,445,154,51),'カメラ',24,BLUE)
  text(d,(xx+21,527),'説明を字幕・音声で返します',21,MUTED)
 elif i==1:
  photo(d,xx+89,233,186,255)
  text(d,(xx+25,517),'10秒後は元の背景へ自動復帰',21,MUTED)
  text(d,(xx+25,554),'JPEGは本体に保存',21,BLUE)
 else:
  photo(d,xx+70,233,224,215)
  for dx,txt in [(12,'新しい画像'),(100,'古い画像'),(188,'削除'),(276,'閉じる')]:label(d,(xx+dx,473,78,42),txt,13,BLUE)
  label(d,(xx+188,423,78,38),'元に戻す',13,BLUE)
  text(d,(xx+24,531),'「削除」は確認画面を表示',20,MUTED)
  text(d,(xx+24,565),'「元に戻す」で削除を取り消し',19,MUTED)
 if i<2:arrow(d,xx+376,373)
text(d,(48,651),'写真を見るときは、ニュースの右隣のフォルダアイコンをタップします。',25)
text(d,(48,700),'撮影にはOpenAI APIキーとWi-Fiが必要です。保存には数秒かかる場合があります。',22,MUTED)
im.save(OUT/'camera-album.png')
