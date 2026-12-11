# Muse Gadget for ESP-Mosaico

ESP-Mosaico（ESP32-S31 / 16 MB）で動く音声ガジェットです。480×480タッチ画面にキャラクター「きなこ」を表示し、声で会話できます。

A voice gadget for ESP-Mosaico (ESP32-S31 / 16 MB). It shows the character “Kinako” on a 480×480 touch display and lets you talk by voice.

**最新版：v2.2.2** · [ファームウェアをダウンロード](releases/Muse-Gadget-Mosaico-v2.2.2.irisfw) · [初期設定](#初期設定--setup) · [使い方](#使い方--usage)

## できること / Features

- **会話 / Chat** — AIボタン長押し、または「Hey Muse」で話しかける。会話AIは Muse / ChatGPT から選択
  Push-to-talk with the AI button, or say “Hey Muse”. Chat AI: Muse or ChatGPT.
- **読み上げ / Speech** — Google TTS / OpenAI TTS / Off、日本語字幕表示
  Google TTS / OpenAI TTS / Off, with Japanese subtitles.
- **カメラ / Camera** — 付属カメラで撮影し、見えたものを日本語で説明。写真は本体に保存・閲覧可能
  Takes a photo with the attached camera, explains it in Japanese, and saves it on the device.
- **ニュース / News** — 種類を選んでRSS見出しを読み上げ。川崎市の天気予報、田園都市線の公式運行情報QRも表示
  Choose news categories, hear Kawasaki weather forecasts, or open official Tokyu service information via QR.
- **見た目 / Appearance** — 背景9種、サングラス7種を切り替え可能（設定は本体に保存）
  9 backgrounds and 7 sunglasses styles, saved on the device.

## 必要なもの / Requirements

- ESP-Mosaico 本体（Vibe Mode 0.2）
- Wi-Fi
- Muse SDKトークン（[発行ページ](https://gadgets.muse.ai/settings/sdk-tokens)）
- 任意：OpenAI APIキー（ChatGPT・カメラ説明用）、Google Cloud TTS APIキー（読み上げ用）

- ESP-Mosaico device (Vibe Mode 0.2), Wi-Fi, and a Muse SDK token ([issue here](https://gadgets.muse.ai/settings/sdk-tokens))
- Optional: OpenAI API key (ChatGPT / camera), Google Cloud TTS API key (speech)

> APIキーやトークンは各自で用意してください。本リポジトリには含まれません。
> Bring your own keys/tokens. None are included in this repository.

## インストール / Install

1. USB-Cで接続し、AIボタンを押しながら電源を入れて Vibe Mode を起動
2. ESP-Mosaico Vibe v26.0.3 で接続と `product_contract = esp-mosaico/v2` を確認
3. リリースの `.irisfw` を System Update で書き込む

```sh
python3 mosaico.py iris system-update --bundle "/path/to/Muse-Gadget-Mosaico.irisfw"
```

1. Connect via USB-C, power on while holding the AI button to enter Vibe Mode.
2. In ESP-Mosaico Vibe v26.0.3, verify the connection and `product_contract = esp-mosaico/v2`.
3. Install the release `.irisfw` via System Update (do not use `idf.py flash`).

## 初期設定 / Setup

**設定するときはVibe Modeではなく、キャラクター画面で通常起動してください。**
Use normal mode (the character screen) for USB setup; Vibe Mode is for firmware installation.

![MacからUSBでWi-Fi・会話AI・APIキーを設定する手順の説明図](docs/images/usb-setup.png)

1. USB-CのデータケーブルでMacとMosaicoを接続し、AIボタンを押さずに起動します。
2. リポジトリ内の [`MosaicoをUSBでセットアップ.command`](MosaicoをUSBでセットアップ.command) を開きます。Mac内のブラウザに設定画面が開きます。
3. **Wi-Fiを追加・変更する**にチェックし、SSIDとWi-Fiパスワードを入力します。
4. **会話AI**と**読み上げ**を選び、必要なトークン・APIキーをそれぞれの欄に入力します。
5. **設定をUSBで保存**を押します。SDKトークンを変更した場合は、本体が再起動してキャラクター画面に戻るまで待ちます。
6. 音声認識・Museの会話を使うには、スマホのMuseアプリで **Settings → Devices → Developer mode** を有効にし、`MuseGadget-XXXXXX` を追加します。SDKトークンの保存とMuseアカウントの認証は別の手順です。

| 入力するもの | 用途 |
|---|---|
| Muse SDKトークン | Museとの接続に使用。スマホ側のアカウント認証も必要です。 |
| OpenAI APIキー | ChatGPTとの会話、カメラ画像の説明、OpenAI TTSに使用。 |
| Google Cloud TTS APIキー | 読み上げでGoogleを選んだときに使用。 |
| ChatGPTの会話モデル | モデル名を入力。初期値は `gpt-4.1-mini`。APIキーとは別の欄です。 |

保存済みのキーを読み出して表示することはありません。空欄のキーは変更しません。キーは本体のNVSに保存され、各サービスへの接続時に使用します。
Saved keys are not displayed; blank key fields keep their current values. Keys are stored in device NVS and used to connect to their services.

Mac側にはPython 3とMosaicoのUSB通信ツールが必要です。ツールを自動で見つけられない場合は、`mosaico.py` のあるワークスペースを指定して起動します。
Python 3 and the Mosaico USB tools are required. If the launcher cannot locate the tools, specify the workspace containing `mosaico.py`:

```sh
python3 mosaico_usb_setup.py --tool-root "/path/to/mosaico-workspace"
```

## 使い方 / Usage

以下の画像は**現在のコードを基にした操作説明図**です。実機写真・スクリーンショットではありません。画面の一部を省略しています。
The images below are instructional diagrams based on the current code, not device photographs or screenshots. Some screen elements are omitted.

### ホーム画面 / Home screen

![ホーム画面のカメラ・背景・サングラス・ニュース・画像フォルダの操作位置](docs/images/home-controls.png)

| 操作したいこと | 操作方法 |
|---|---|
| AIと会話する | **AIボタンを押して話し、離す**と送信します。設定で有効にしていれば **「Hey Muse」** でも開始できます。 |
| 本体の設定を開く | ホーム画面を**左へスワイプ**します。ホームへ戻るときは右へスワイプします。 |
| 背景を変える | 左下の**背景アイコン**をタップ。9種類を順番に切り替えます。 |
| サングラスを変える | 背景アイコンの右隣をタップ。黒・オレンジと追加5色の計7種類です。アイコンは次に切り替わる色を示します。 |
| ビルドバージョンを確認する | ホーム画面の左上に `v2.2.2` のように小さく表示します。実行中のファームウェアのバージョンです。 |
| 通常画面の画像を変える | **表示画像**をタップ。従来のキャラクター、追加画像3枚、3枚の自動切り替え（24秒間隔）の順です。背景・サングラスを押すと従来の表示へ戻ります。 |
| ニュースを聞く | **ニュース**をタップし、次のメニューから種類を選びます。RSS・気象庁のデータを直接取得し、選択中のTTSで読み上げます。 |

Hold the AI button while speaking and release it to send. “Hey Muse” works when enabled. Swipe left for settings. The bottom buttons cycle backgrounds and sunglasses, read news, and open the photo folder.

### ニュースメニュー

ニュース速報／AIニュース／芸能ニュース／経済ニュース／地方ニュース／京都サンガニュース／天気予報／電車運行情報／その他／設定を表示します。

- **地方・天気**の初期地域は神奈川県川崎市。天気は気象庁の神奈川県東部の予報です。
- **電車運行情報**は田園都市線向け。東急電鉄の公式運行情報へ進むQRコードをスマホで読み取ります。本体による運行状況の取得・読み上げは未対応です。
- **その他**はスポーツ、科学・文化、国際ニュース。
- **設定**で見出し件数（1〜3件）、地域、読み上げ方法を変更します。読み上げ設定は会話と共通です。
- 速報・経済などはNHK、AIはITmedia、芸能はYahoo!、地方・京都サンガはGoogleニュースRSSを使用します。取得できないときはエラーを表示します。

### カメラで説明・写真を確認 / Camera and saved photos

![撮影・10秒間の写真表示・保存画像フォルダでの閲覧の流れ](docs/images/camera-album.png)

1. **電源を切った状態で**、付属カメラを画面正面から見て**左側の拡張スロット**へ取り付けます。
2. 通常起動し、Wi-FiとOpenAI APIキーを設定します。
3. ホームの**カメラ**をタップします。「何が見える」「カメラで説明」と話して開始することもできます。
4. 写真を保存し、画面へ**10秒間**表示してから、元のキャラクター・背景に自動で戻ります。AIによる説明は字幕と、選択中のTTSで返します。保存処理には数秒かかる場合があります。
5. 保存画像は、**ニュースの右隣のフォルダアイコン**をタップして開きます。**新しい画像／古い画像**で移動し、**削除**→**削除する**で現在の写真を削除できます。**元に戻す**で直前の削除を取り消せます。**閉じる**でホームへ戻ります。フォルダ閲覧中は10秒で閉じません。

削除画像は同じ保存領域の `.trash` に移動するため、取り消せます。完全消去や容量の解放は行いません。動画ファイルの追加・MP4再生は、この版では未対応です。

撮影画像は本体の `/nand/data/photos/` にJPEGで保存され、再起動後も残ります。既存画像を自動で削除したり、保存領域を自動初期化したりしません。

会話AIがMuseでも、**ホームのカメラボタンによる画像の説明にはOpenAIを使用**します。通常会話の音声認識はMuseを使用します。

With power off, attach the camera to the left expansion slot. Configure Wi-Fi and an OpenAI API key, then tap **カメラ**. The photo is shown for 10 seconds and saved as JPEG. Tap the folder next to **ニュース** to browse; use **閉じる** to return. The home-screen camera button uses OpenAI even when Muse is selected for normal conversation.

### 困ったとき / Troubleshooting

| 症状 | 確認すること |
|---|---|
| USB設定画面から通信できない | データ対応USBケーブルで接続し、本体をキャラクター画面で起動してください。Mac側のMosaicoツールの場所も確認します。 |
| 説明の字幕は出るが無音 | スピーカーの有効化・音量・読み上げの選択・選択したTTSのAPIキーを確認します。 |
| 更新直後に「カメラから画像が届きません」 | v2.2.2では撮影前のハードウェアリセットと設定再適用を追加しました。実機で更新直後の撮影、および画像一覧を開いた後の再撮影・保存を確認しています。改善しない場合は電源・USBを切って10秒後に再起動してください。 |
| 更新後、または保存・閲覧後に撮影できない | v2.2.2へ更新してください。撮影前にSC101IOTをハードウェアリセットし、解除後に設定を再適用します。NANDとカメラのDMA共有制御も維持しています。 |
| 起動を繰り返す | まず充電とUSB給電状態を確認してください。低残量時の報告がありますが、原因は未確定です。再発する場合は、表示画面と発生時の操作を記録してください。 |

v2.2.2 resets the SC101IOT sensor before reapplying its format on each capture. The v2.1.1 DMA sharing fix after photo storage or browsing is retained. If a hardware fault persists, fully power off and disconnect USB for 10 seconds before starting normally. Repeated-start reports at low battery remain under investigation; check charging and USB power first.

## ソースからビルド / Build from source

ESP-IDF（commit `7b9cc1ac`）の ESP32-S31 環境で：

```sh
bash rebuild.sh   # 出力 / output: esp32/build/*.irisfw
```

Python `cryptography` が必要です。
Requires Python `cryptography`.

## 注意 / Notes

- OpenAI / Google のAPI利用料は各自の負担です。
  You pay your own OpenAI / Google API usage.
- カメラ画像は説明のために OpenAI へ送信されます。本体にも JPEG で保存されます。
  Camera images are sent to OpenAI for description and also saved on the device as JPEG.
- 最新ファームウェアは **v2.2.2**。
  Latest firmware: **v2.2.2**.

## ライセンス / License

[LICENSE](LICENSE) を参照してください。 / See [LICENSE](LICENSE).
