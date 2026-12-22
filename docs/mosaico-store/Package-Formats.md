# アプリ本体とIDEA公開用パッケージ

最新版の配布物は [v2.3.0-beta2 のGitHub Release](https://github.com/2ndarystorage/muse-gadget-mosaico/releases/tag/v2.3.0-beta2) にあります。開発版（Pre-release）です。

| ファイル | 用途 |
|---|---|
| [Muse-Gadget-Mosaico-v2.3.0-beta2.irisfw](https://github.com/2ndarystorage/muse-gadget-mosaico/releases/download/v2.3.0-beta2/Muse-Gadget-Mosaico-v2.3.0-beta2.irisfw) | アプリを本体へインストールする更新パッケージ。公開サイトの「Add Iris Firmware」へ登録する本体ファイルもこれです。 |
| [Muse-Gadget-Mosaico-v2.3.0-beta2-IDEA.zip](https://github.com/2ndarystorage/muse-gadget-mosaico/releases/download/v2.3.0-beta2/Muse-Gadget-Mosaico-v2.3.0-beta2-IDEA.zip) | 同じirisfwに、3言語の紹介文、背景付きカバー、静止説明画像、Mac用USBツール、端末一覧用の中英表示・きなこアイコンをまとめた公開用一式。 |

`.irisfw` が「Firmware用」「Software用」で別々の拡張子になるわけではありません。書き換える領域（アプリ・追加データ、Vibe Mode本体など）は内部のマニフェストで区別します。このアプリのirisfwはアプリ本体・パーティション表・起動動画データを含み、Vibe Mode本体や認証情報の書き換え成分を含みません。

[公式FAQ](https://mosaico.ai/en/faq)では、IDEA CenterもVibe Mode v0.2以降向けのirisfwを受け付け、「Add Iris Firmware」から登録する方法が案内されています。binをirisfwへ単に改名しても更新パッケージにはなりません。

## 公開サイトへの反映

1. 既存アプリを管理できるアカウントでログインし、そのアプリの編集を開きます。新規アプリとして重複登録しないでください。
2. アプリ本体の登録欄（Add Iris Firmware）へ `.irisfw` を指定します。
3. サイトがIDEA公開用ZIPの一括取込を提供している場合は、`-IDEA.zip` を使えます。ただし、使用した公式ツールのこの形式は仕様書上 **確定草案** で、本番サイトの一括取込対応・受付・審査は未確認です。
4. 一括取込がない場合はZIPを展開し、`README.md`の本文を説明欄へ、`web/cover-*.png`をカバー欄へ、`attachments/Mosaico-USB-Setup-Mac-v1.0.1.zip`を添付欄へ登録してください。ZIP内の相対画像参照は、編集画面でアップロードした画像、またはGitHub上の絶対URLへ置き換えます。
5. プレビューを確認して保存・送審し、受付・審査結果を確認します。GitHubへのアップロードだけでは、サイトやインストールコードは更新されません。

## ZIPの中身

```text
manifest.json                    公開用の全ファイル・サイズ・ハッシュ
README.md                        日英中の紹介・操作説明とbeta2の注意
CHANGELOG.md                     beta2変更点
firmware/app.irisfw               公開済みbeta2とバイト単位で同じアプリ本体
web/                             背景付きカバーと静止操作説明画像
attachments/                     Mac用ツール・アプリとフォントのライセンス
device/en/                       英語の一覧表示・フォント・64×64きなこアイコン
device/zh-CN/                    中国語の一覧表示・フォント・64×64きなこアイコン
```

公開用ZIPは `mosaico-ideas/release/1`、端末表示は `mosaico-ideas/display/1` です。公式mosaico-toolsの`package_project`と`validate_release`で、内包irisfw・変更禁止領域・画像仕様・文字配置・全参照・サイズ・ハッシュを検査しています。これは本番サイトへの受理や、My IDEAsでの実際のアイコン表示を保証するものではありません。

公式の現行検査はWeb画像を単一フレームに制限するため、このZIPではGIFアニメの代わりに4枚の静止説明画像を収録しています。GIF版は[紹介ページの素材](Publishing-Guide.md)に残しています。

## 再生成

公式esp-mosaico-utilsと、必要なホストライブラリ、Noto Sans SCのフォント・OFLを用意して実行します。フォントの全ファイルは公開ZIPへ入れず、端末表示に必要な字形だけを収録します。

```sh
python3 tools/build_ideas_release.py \
  --utils /path/to/esp-mosaico-utils \
  --font /path/to/NotoSansSC-Medium.ttf \
  --font-license /path/to/NotoSansSC-OFL.txt \
  --firmware /path/to/Muse-Gadget-Mosaico-v2.3.0-beta2.irisfw \
  --output /path/to/Muse-Gadget-Mosaico-v2.3.0-beta2-IDEA.zip
```

ツールの必要環境はスクリプト冒頭を参照してください。`-IDEA.zip`自体はSystem Updateへ渡さず、内包の`firmware/app.irisfw`を使います。
