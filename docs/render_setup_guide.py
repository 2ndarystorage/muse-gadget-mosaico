#!/usr/bin/env python3
"""Render setup instruction diagrams, not device screenshots. Needs Pillow."""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont
p=argparse.ArgumentParser();p.add_argument('--font',default='/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc');a=p.parse_args()
OUT=Path(__file__).parent/'images'
def font(n):return ImageFont.truetype(a.font,n)
def text(d,x,y,s,n=26,c='#193B3A'):
 d.text((x,y),s,font=font(n),fill=c,anchor='lt')
im=Image.new('RGB',(1280,1000),'#F2F7F5');d=ImageDraw.Draw(im)
text(d,45,35,'はじめてのセットアップ：この順に進めます',38)
text(d,45,93,'Mac用USBツールの操作説明図です。実機スクリーンショットではありません。',20,'#58706B')
items=[('1','通常起動で接続','本体のキャラクター画面を表示。データ対応USBケーブルでMacへ。'),('2','Macでツールを開く','ZIPを展開 → Mosaico-USB-Setup.command をダブルクリック。'),('3','Wi-Fiと必要なキーを入力','Wi-Fiの変更にチェック。会話AI・読み上げを選び、キーを貼り付け。'),('4','「設定を本体へ送る」','Macだけに記憶する操作とは別です。再起動後は状態を読み直します。'),('5','接続を確認して会話する','Museアプリで登録・認証 → Museの接続を確認 → 本体で声を試す。')]
for i,(num,title,body) in enumerate(items):
 y=145+i*133
 d.rounded_rectangle((40,y,1240,y+112),20,fill='white')
 d.ellipse((63,y+24,121,y+82),fill='#317C6B');text(d,83,y+35,num,30,'white')
 text(d,146,y+20,title,28);text(d,146,y+65,body,23,'#526B66')
d.rounded_rectangle((40,830,1240,957),18,fill='#FFF0D8')
text(d,65,850,'起動モードを使い分けます',26)
text(d,65,896,'アプリ更新 → Vibe Mode　／　Wi-Fi・APIキー設定 → 通常のキャラクター画面',23)
im.save(OUT/'setup-steps.png',optimize=True)
im=Image.new('RGB',(1280,840),'#F2F7F5');d=ImageDraw.Draw(im)
text(d,45,35,'保存できた？ この表示を確認',38)
text(d,45,94,'表示例の説明図です。実際のSSID・IPアドレス・キーは載せていません。',21,'#58706B')
d.rounded_rectangle((45,150,1235,420),22,fill='white')
for i,line in enumerate(['Wi-Fi：接続済み','Muse SDK：設定済み　Museアプリ：紐づけ済み','Muse接続：接続済み','使用するOpenAI / Google TTS：設定済み']):text(d,77,180+i*55,line,27)
d.rounded_rectangle((45,452,1235,520),15,fill='#DAEEE3')
text(d,75,472,'「Museとの接続に成功しました。」が出たら、本体で会話を試します。',25)
text(d,60,558,'「設定済み」は、キーが保存されていることを表します。',25)
text(d,60,609,'OpenAI・Googleの有効性や実際の読み上げは、本体で確認してください。',24)
text(d,60,680,'次回は「記憶した設定を本体へ送る」で再入力を省けます。',25)
text(d,60,735,'デバイストークン未設定でも、Museが接続済みなら通常は追加不要です。',23)
im.save(OUT/'setup-check.png',optimize=True)
