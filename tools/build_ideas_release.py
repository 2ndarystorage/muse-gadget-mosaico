#!/usr/bin/env python3
"""Build a validated IDEA publication ZIP around an unchanged .irisfw.
Needs the official mosaico-tools/shared checkout, Pillow, freetype-py,
libraqm, jsonschema, markdown-it-py and the Iris host dependencies.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASE = 'https://github.com/2ndarystorage/muse-gadget-mosaico'

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--utils', type=Path, required=True)
    parser.add_argument('--font', type=Path, required=True)
    parser.add_argument('--font-license', type=Path, required=True)
    parser.add_argument('--firmware', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    utils = args.utils.resolve()
    sys.path[:0] = [str(utils), str(utils/'mosaico-tools/tools')]
    from mosaico_cli.ideas_archive import package_project
    from mosaico_cli.ideas_firmware import validate_firmware
    manifest, _ = validate_firmware(args.firmware.read_bytes())
    version = manifest['release']
    with tempfile.TemporaryDirectory(prefix='kinako-ideas-') as tmp:
        root = Path(tmp)
        (root/'web').mkdir(); (root/'sources').mkdir()
        def put(source, target):
            p = root/target; p.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, p)
        source = ROOT/'docs/mosaico-store'
        resources = set()
        def local_image(name):
            original = source/'images'/name
            if not original.is_file(): original = ROOT/'docs/images'/name
            target = 'web/'+name
            put(original, target); resources.add(target)
            return target
        chapters = []
        for name in ['README.md', 'README.en.md', 'README.zh-CN.md']:
            text = (source/name).read_text()
            text = '\n'.join(line for line in text.splitlines() if not line.startswith('[日本語]'))
            # Publication images must be single-frame, so use static guide cards.
            text = text.replace('images/quick-tour.gif', 'images/guide-01.png')
            def link(match):
                dest = match.group(1)
                if dest.startswith('images/'): return ']('+local_image(dest.split('/')[-1])+')'
                if dest.startswith('https://raw.githubusercontent.com/') and '/docs/images/' in dest:
                    return ']('+local_image(dest.rsplit('/',1)[-1])+')'
                if '://' not in dest and not dest.startswith('#'):
                    path = (source/dest.split('#')[0]).resolve().relative_to(ROOT).as_posix()
                    return ']('+BASE+'/blob/main/'+path+')'
                return match.group(0)
            chapters.append(re.sub(r'\]\(([^)]+)\)', link, text))
        intro = f'''# Kinako / Muse Gadget {version} — Pre-release

このZIPはIDEA公開用の一式です。内包アプリは **{version}（開発版）** です。起動動画・音声、画面の日本語/英語/簡体字中国語切替、beta1の起動クラッシュ修正を含みます。全機能の実機検証は継続中です。

This IDEA package contains **{version}, a pre-release** with the boot movie/audio, Japanese/English/Simplified Chinese interface selection, and the beta1 boot-crash fix. Full hardware feature validation is ongoing.

此IDEA发布包包含 **{version} 测试版**，新增启动视频与音频、日英中界面切换，并修复beta1启动崩溃。全部功能的实机验证仍在继续。

以下の使い方はv2.2.2を基準にした基本機能の説明です。後半の「言語切替は未対応」はv2.2.2についての記述です。 / The guides below describe the v2.2.2 baseline; their language-switching limitation applies to v2.2.2, not this beta. / 下方指南以v2.2.2为基准，语言切换限制仅适用于v2.2.2。

'''
        cards = '\n\n'.join('![Operation guide '+str(i)+']('+local_image(f'guide-0{i}.png')+')' for i in range(2,5))
        (root/'README.md').write_text(intro+'\n\n---\n\n'.join(chapters)+'\n\n'+cards+'\n')
        (root/'CHANGELOG.md').write_text(f'''# {version} (Pre-release)

- 起動時の動画・音声、画面言語の日本語・英語・簡体字中国語切替を追加。
- beta1の外部RAMスタックからの動画マッピングによる異常終了を修正。
- 24件のテスト、System Update・通常起動を確認。全機能の実機検証は継続中。
- 本パッケージは既存irisfwを変更せず格納し、掲載画像・説明・Mac用ツール・中英の端末表示資源を付加。
- boot movie/audio, JA/EN/zh-CN UI selection, beta1 startup crash fix. Hardware feature validation is ongoing.
''')
        put(ROOT/'esp32/components/muse/kinako/originals/main.png', 'sources/icon.png')
        put(args.font, 'sources/font.ttf')
        put(args.font_license, 'attachments/Font-OFL.txt')
        put(ROOT/'LICENSE', 'attachments/LICENSE.txt')
        put(ROOT/'downloads/Mosaico-USB-Setup-Mac-v1.0.1.zip', 'attachments/Mosaico-USB-Setup-Mac-v1.0.1.zip')
        covers = ['web/cover-ja.png', 'web/cover-en.png', 'web/cover-zh.png']
        for name in covers: resources.discard(name)
        config = {
            'schema':'mosaico-ideas/project-release/1',
            'project':{'title':'Kinako - Muse Gadget for ESP-Mosaico',
                'categories':['audio','display','communication'], 'boards':['camera'],
                'tags':['Kinako','Muse','ChatGPT','news','camera'], 'license':'Apache-2.0',
                'external_links':[{'label':'GitHub','url':BASE,'platform':'github'}]},
            'website':{'readme':'README.md','changelog':'CHANGELOG.md','covers':covers,
                'resources':sorted(resources),'attachments':[
                    'attachments/Mosaico-USB-Setup-Mac-v1.0.1.zip',
                    'attachments/LICENSE.txt','attachments/Font-OFL.txt']},
            'device':{'default_locale':'en','presentations':{
                'en':{'name':'Kinako','description':'Your desk companion.\nAI chat, camera, news.\nPre-release '+version,
                    'font':'sources/font.ttf','icon':'sources/icon.png'},
                'zh-CN':{'name':'Kinako 小伙伴','description':'桌面语音小伙伴。\nAI聊天、拍照解说、新闻。\n测试版 '+version,
                    'font':'sources/font.ttf','icon':'sources/icon.png'}}}}
        (root/'mosaico-ideas.json').write_text(json.dumps(config, ensure_ascii=False))
        result = package_project(root, args.output, bundle=args.firmware)
    output = args.output.resolve()
    output.with_suffix(output.suffix+'.sha256').write_text(hashlib.sha256(output.read_bytes()).hexdigest()+'  '+output.name+'\n')
    print(json.dumps(result, indent=2))

if __name__ == '__main__': main()
