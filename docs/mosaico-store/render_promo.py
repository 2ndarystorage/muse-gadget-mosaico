#!/usr/bin/env python3
"""Lay out promotional typography and illustrated guide cards; requires Pillow.
These are promotional graphics, never device screenshots.
"""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont, ImageOps
ROOT=Path(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('--font',default='/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc');a=p.parse_args()
def font(n):return ImageFont.truetype(a.font,n)
def txt(d,xy,t,n=28,c='#183E3B'):d.text(xy,t,font=font(n),fill=c,anchor='lt')
hero=Image.open(ROOT/'images/kinako-room-hero.png').convert('RGB')
for lang,lines,sub in [('ja',['おしゃべりも、','お知らせも。','きなこと一緒。'],'話す・見る・聴く、デスクの小さな相棒。'),('en',['Say hello','to your little','desk companion.'],'Talk. Explore. Listen. Meet Kinako.'),('zh',['会聊天，','会播报。','和 Kinako 一起。'],'聊天・拍照解说・新闻朗读')]:
 im=ImageOps.fit(hero,(1440,810));d=ImageDraw.Draw(im)
 txt(d,(65,65),'KINAKO  /  MUSE GADGET',23)
 for i,line in enumerate(lines):txt(d,(65,170+i*83),line,55 if lang=='en' else 61)
 txt(d,(65,470),sub,23)
 d.rounded_rectangle((65,530,540,590),20,fill='#FCE2B9');txt(d,(90,548),'ESP-MOSAICO  |  480 × 480',24)
 txt(d,(65,748),'AI illustration / Promotional artwork',17,'#53645D')
 im.save(ROOT/'images'/f'cover-{lang}.png',optimize=True)
frames=[]
cards=[('01','話す。きなこが答える。','AIボタンを押して話し、離すと送信。',['会話AI：Muse / ChatGPT','読み上げ：Google / OpenAI / 字幕のみ','「Hey Muse」も設定で有効にできます。']),('02','見る。写真の中身を説明。','ホームの「カメラ」をタップ。',['付属カメラは本体の左側へ装着。','撮影画像を約10秒表示し、本体に保存。','写真フォルダで閲覧・削除・取り消し。']),('03','聴く。ニュースも天気も。','「ニュース」から気になるジャンルへ。',['速報・AI・芸能・経済・地方・サンガなど。','ニュースと天気のデータを直接取得。','電車運行情報は公式ページへのQR表示。']),('04','始める。Macからかんたん設定。','USB接続 → ツール起動 → 入力して保存。',['Mosaico-USB-Setup.command を開きます。','Wi-Fi・トークン・APIキーをまとめて設定。','希望すればMacのキーチェーンに記憶。'])]
for num,title,sub,body in cards:
 im=Image.new('RGB',(1200,750),'#F4F9F2');d=ImageDraw.Draw(im)
 d.rounded_rectangle((34,34,1166,716),32,fill='#FFFDF6')
 d.rounded_rectangle((70,70,162,118),16,fill='#FBCB91');txt(d,(95,80),num,30)
 txt(d,(70,163),title,43);txt(d,(70,240),sub,28)
 for j,line in enumerate(body):
  d.ellipse((77,337+j*78,89,349+j*78),fill='#4D9282');txt(d,(110,326+j*78),line,28)
 txt(d,(70,653),'v2.2.2 公開版の操作ガイド・説明図（実機キャプチャではありません）',18,'#60726C')
 im.save(ROOT/'images'/f'guide-{num}.png',optimize=True);frames.append(im)
frames[0].save(ROOT/'images/quick-tour.gif',save_all=True,append_images=frames[1:],duration=3300,loop=0,optimize=False)
