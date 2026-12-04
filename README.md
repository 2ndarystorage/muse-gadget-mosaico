# Muse Gadget for ESP-Mosaico

ESP-Mosaico（ESP32-S31 / 16 MB）で動く音声ガジェットです。480×480タッチ画面にキャラクター「きなこ」を表示し、声で会話できます。

A voice gadget for ESP-Mosaico (ESP32-S31 / 16 MB). It shows the character “Kinako” on a 480×480 touch display and lets you talk by voice.

## できること / Features

- **会話 / Chat** — AIボタン長押し、または「Hey Muse」で話しかける。会話AIは Muse / ChatGPT から選択
  Push-to-talk with the AI button, or say “Hey Muse”. Chat AI: Muse or ChatGPT.
- **読み上げ / Speech** — Google TTS / OpenAI TTS / Off、日本語字幕表示
  Google TTS / OpenAI TTS / Off, with Japanese subtitles.
- **カメラ / Camera** — 付属カメラで撮影し、見えたものを日本語で説明。写真は本体に保存・閲覧可能
  Takes a photo with the attached camera, explains it in Japanese, and saves it on the device.
- **ニュース / News** — NHK RSSの見出しを取得して読み上げ
  Fetches NHK RSS headlines and reads them aloud.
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

1. Macで `MosaicoをUSBでセットアップ.command` を開くか、本体の **設定** 画面で Wi-Fi と各キーを入力
2. スマホのMuseアプリで **Settings → Devices → Developer mode** を有効にし、`MuseGadget-XXXXXX` を追加

1. On Mac, run `MosaicoをUSBでセットアップ.command`, or enter Wi-Fi and keys in the device **Settings**.
2. In the Muse app, enable **Settings → Devices → Developer mode** and add `MuseGadget-XXXXXX`.

キーは本体のNVSにのみ保存され、外部に送信されません（各AI/TTSサービスの利用時を除く）。
Keys are stored only in the device NVS and are never sent anywhere except to their own services.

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
- 現在の安定版は **v2.1.1**（実機で通常起動・連続撮影を確認済み）。
  Current stable release: **v2.1.1**, verified on real hardware.

## ライセンス / License

[LICENSE](LICENSE) を参照してください。 / See [LICENSE](LICENSE).
