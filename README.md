# Muse Gadget for ESP-Mosaico — きなこ

![背景付ききなこの紹介用イラスト](docs/mosaico-store/images/cover-ja.png)

**[きなこの紹介・使い方](docs/mosaico-store/README.md)** · **[English](docs/mosaico-store/README.en.md)** · **[简体中文](docs/mosaico-store/README.zh-CN.md)** · [Mosaico掲載用素材](docs/mosaico-store/Publishing-Guide.md)

*カバーはAI生成の紹介用イラストです。実機画面ではありません。*

ESP-Mosaicoの480×480タッチ画面に「きなこ」を表示し、声で会話できるアプリです。カメラで撮ったものの説明、ニュース・天気の読み上げ、写真の保存・閲覧にも対応しています。

## ダウンロード

**最新開発版： [v2.3.0-beta2（Pre-release）](https://github.com/2ndarystorage/muse-gadget-mosaico/releases/tag/v2.3.0-beta2)**。アプリ本体の `.irisfw` と、紹介文・画像・Mac用ツールをまとめた `-IDEA.zip` を配布しています。[形式の違いと公開方法](docs/mosaico-store/Package-Formats.md)。以下の機能説明・通常配布リンクは公開版v2.2.2を基準にしています。

| ファイル | 用途・バージョン |
|---|---|
| **[本体ファームウェアをダウンロード](https://github.com/2ndarystorage/muse-gadget-mosaico/raw/refs/heads/main/releases/Muse-Gadget-Mosaico-v2.2.2.irisfw)** | ESP-Mosaico用アプリ **v2.2.2**。Vibe ModeのSystem Updateからインストールします。 |
| **[Mac用USBセットアップツールをダウンロード（ZIP）](https://github.com/2ndarystorage/muse-gadget-mosaico/raw/refs/heads/main/downloads/Mosaico-USB-Setup-Mac-v1.0.2.zip)** | Mac用ツール **v1.0.2**。Wi-Fi・Muse SDKトークン・APIキーなどをUSBで設定できます。**一般公開・ログイン不要**です。 |
| [Mac用ツールの詳しい使い方](mac-usb-setup/Getting-Started.md) | 必要なもの、起動方法、設定の記憶、トラブル対応。ZIP内にも同梱しています。 |

Mac用ツールには **Python 3.9以降**が必要です。USB通信ライブラリは同梱しているため、別のGatewayやESP-IDF、pipでのライブラリ追加は不要です。

**[初めての方はこちら：Wi-Fi・トークン・APIキーの設定を5ステップで案内](#macからusbで初期設定する)**

本体へアプリを入れたら、通常のキャラクター画面で起動して初期設定へ進みます。

[インストール](#本体にインストールする) · [初期設定](#macからusbで初期設定する) · [使い方](#使い方) · [困ったとき](#困ったとき) · [ビルド](#ソースからビルドする)

## Claude・DeepSeek・GLM・Qwen・Geminiで音声会話する（ソースからビルドした場合）

Claude対応を含むビルドでは、設定の **AI & VOICE** を開き、**Claude API key** に
AnthropicのAPIキーを保存して、**Chat AI** を **Claude** に切り替えます。
**DeepSeek API key** にDeepSeekのキーを保存し、**Chat AI** を **DeepSeek** にすると、
`deepseek-flash` で会話できます。

Claudeの既定モデルは `claude-haiku-4-5` です。**Claude model** で変更できます。

Muse SDKトークンは音声認識に使います。読み上げは **TTS** で Google、OpenAI、Off
から選びます。GoogleまたはOpenAIを選んだ場合は対応するTTS用キーも設定してください。
Claudeを選ぶと、Museで文字起こしした発話と直近の会話がAnthropicに送信されます。
**Clear conversation** で履歴を消去できます。

GeminiはGoogle AI Studioで発行したAPIキーを使い、`gemini-helium` で会話します。
GLMにはZ.aiの標準APIキーを使います。Alibaba Cloud Model StudioのQwenでは、
USBのHTML設定ツールで、キーを発行したリージョン、ワークスペースID、モデルIDを指定します。
リージョンの初期値は日本（東京）です。Windowsでは `Start-API-Setup.cmd`、
macOSでは `Start-API-Setup.command` でHTML画面を開きます。

## できること

| 機能 | 内容 |
|---|---|
| 音声で会話 | AIボタンを押して話す、または設定で「Hey Muse」を有効化。会話AIはMuse／ChatGPTから選べます。 |
| 日本語字幕・読み上げ | Google Cloud TTS／OpenAI TTS／字幕のみを選べます。音声認識はMuseを使用します。 |
| カメラで説明 | 付属カメラで撮影し、OpenAIが写っているものを説明します。 |
| 写真フォルダ | 撮影画像を本体に保存し、閲覧・削除・削除の取り消しができます。 |
| ニュース・天気 | 種類を選んで読み上げ。初期地域は川崎市です。 |
| 見た目の変更 | 背景9種、サングラス7種、追加画像3枚と24秒ごとの自動切り替え。 |
| Macから設定 | USB経由で入力し、必要に応じてmacOSキーチェーンに記憶できます。 |

## 必要なもの

- ESP-Mosaico本体と、USB-Cの**データ対応**ケーブル。
- インターネットに接続できるWi-Fi。
- Museアプリ、Muse SDKトークン（[トークン発行ページ](https://gadgets.muse.ai/settings/sdk-tokens)）。
- 使用する機能に応じて、OpenAI APIキーまたはGoogle Cloud TTS APIキー。
- USBで初期設定する場合はMacとPython 3.9以降（[Pythonの入手先](https://www.python.org/downloads/macos/)）。
- カメラ機能を使う場合はESP-Mosaico付属のカメラモジュール。

キー・トークンは各自のアカウントで用意してください。配布ファイルには含まれていません。OpenAI・Googleなどの利用料金は、各サービスの契約に従います。

## 本体にインストールする

1. 上のダウンロード欄から、最新の `.irisfw` を保存します。
2. USB-Cで接続し、**AIボタンを押しながら電源を入れてVibe Modeを起動**します。
3. ESP-Mosaico Vibeで本体を接続し、**System Update**から `.irisfw` を選んでインストールします。
4. 通常のキャラクター画面が出たら、左上のビルドバージョンを確認します。

Mac用セットアップツールは、Wi-Fi・キーなどの設定用です。本体ファームウェアのインストールには、上記のSystem Updateを使います。

<details>
<summary>既存のMosaico開発環境から更新する場合</summary>

接続先の `product_contract = esp-mosaico/v2` を確認し、`mosaico.py` のある開発ワークスペースから実行します。

```sh
python3 mosaico.py iris system-update --bundle "/path/to/Muse-Gadget-Mosaico-v2.2.2.irisfw"
```

保持型Vibe Modeの構成では、`idf.py flash` やフラッシュ全体の消去を行わず、System Updateを使用してください。

</details>

## MacからUSBで初期設定する

**アプリを入れたら、最初にここを設定してください。** スマホのMuseアプリ側の登録・認証も必要です。

**[Mac用USBセットアップツールをダウンロード（v1.0.2 ZIP）](https://github.com/2ndarystorage/muse-gadget-mosaico/raw/refs/heads/main/downloads/Mosaico-USB-Setup-Mac-v1.0.2.zip)** · **[詳しい初回設定ガイド](mac-usb-setup/Getting-Started.md)**

![通常起動・ツール起動・入力・本体送信・接続確認の5ステップを示す操作説明図](docs/images/setup-steps.png)

### 1. キャラクター画面でUSB接続

**AIボタンもBOOTボタンも押さずに通常起動**し、データ対応USB-CケーブルでMacへ接続します。Vibe Modeはアプリ更新用です。Wi-Fi・キーの設定では通常のキャラクター画面を使います。他のGateway・USBミラー・開発ツールは終了し、Mosaicoは1台だけ接続してください。

### 2. ZIPを展開し、設定画面を開く

ZIPを展開し、**`Mosaico-USB-Setup.command`** をダブルクリックします。Macには **Python 3.9以降**が必要です。`.command`だけを移動せず、Python・HTML・vendorを含むフォルダ全体を保管します。開いたターミナルはそのままにしてください。

ブラウザはこのMac内の`127.0.0.1`で開き、番号は起動ごとに変わります。自動で開かなければ、ターミナルに表示されたURLを開きます。**「本体の状態を読み直す」** で認識を確認します。

### 3. Wi-Fi・必要なキーを入力

初めてWi-Fiを入れる場合は **「Wi-Fiを追加・変更する」** にチェックし、**「近くのWi-Fiを検索」** または直接入力でSSIDを設定し、Wi-Fiパスワードを入力します。既に接続済みならチェックは不要です。

次に、**会話AI・読み上げ**を選び、使うものだけ入力します。

| 項目 | 何を入れる？ |
|---|---|
| **Muse SDKトークン** | [SDK tokensページ](https://gadgets.muse.ai/settings/sdk-tokens)で発行した`mgst_`から始まる48文字。**ChatGPTを選んでも音声認識はMuseを使います** |
| **OpenAI APIキー** | ChatGPTとの会話・カメラ画像説明・OpenAI TTSを使う場合 |
| **Google Cloud TTS APIキー** | 読み上げにGoogleを選ぶ場合 |
| **ChatGPTの会話モデル** | 初期値`gpt-4.1-mini`。**APIキー欄とは別の欄**へ入力 |
| **Museの詳細設定** | 通常は変更不要。デバイストークン等を接続先から発行・指定された場合のみ入力 |

| 使い方の例 | 会話AI | 読み上げ | 必要なキー |
|---|---|---|---|
| Museで会話してGoogleで読む | Muse | Google | Muse SDKトークン＋Google TTSキー |
| ChatGPTで会話してOpenAIで読む | ChatGPT | OpenAI | Muse SDKトークン＋OpenAIキー |
| 音声入力して字幕で見る | Muse | 字幕のみ | Muse SDKトークン |

声を出す場合は **「スピーカーを有効にする」** をオンにし、音量を0より大きくします。

### 4. 「設定を本体へ送る」を押す

**「入力した設定をMacに記憶する（キーチェーン）」** をオンにすると、次回の入力を省けます。画面下の **「設定を本体へ送る」** を押し、送信結果を確認してください。旧版では同じ操作が「設定をUSBで保存」と表示される場合があります。

**「Macだけに記憶する」はMacへの保存のみで、本体へは送りません。** SDKトークンを変更すると本体が再起動します。キャラクター画面へ戻ったら **「本体の状態を読み直す」** を押します。

### 5. Museアプリで登録・接続確認

スマホのMuseアプリでデバイス登録・認証を行います。対応するアプリでは **Settings → Devices → Developer mode** を有効にし、`MuseGadget-XXXXXX`を追加します。SDKトークンを保存するだけでは、スマホ側の登録・認証は完了しません。

Macのツールで **「Museの接続を確認」** を押します。

![設定完了時に確認するWi-Fi・Muse・APIキーの状態を示す説明図](docs/images/setup-check.png)

- **Wi-Fi：接続済み**
- **Muse SDK：設定済み、Museアプリ：紐づけ済み、Muse接続：接続済み**
- **使用するOpenAI／Google TTS：設定済み**

「Museとの接続に成功しました」と出たら、本体のAIボタンを押して短く話し、離して字幕・音声の返答を確認します。**キーの「設定済み」は保存済みの意味です。OpenAIやGoogleのキーの有効性・利用設定・読み上げ成功までは確認していません。**

デバイストークンが未設定でも、Museアプリが紐づけ済みでMuseに接続できていれば、通常は詳細設定への追加入力は不要です。

### 次回から入力を省く

通常起動してUSB接続し、**「記憶した設定を本体へ送る」** を押せば再送信できます。一部を変更するなら **「記憶した入力内容を呼び出す」** を使います。キーそのものは画面へ表示しません。

**「空欄のキーにはMacに記憶したキーを使う」** がオンなら保存値を再利用し、オフなら空欄のキーは本体の既存値を変更しません。Wi-Fiパスワードの再利用は保存済みと同じSSIDの場合だけです。終了は起動したターミナルで **Control+C**。設定は本体に残ります。

[接続できないとき・詳しい手順・Macに記憶する仕組み](mac-usb-setup/Getting-Started.md)

## 使い方

以下の画像はコードを基にした**操作説明図**です。実機写真・スクリーンショットではなく、画面の一部を省略しています。

### ホーム画面

![ホーム画面のカメラ・表示画像・背景・サングラス・ニュース・写真フォルダの配置](docs/images/home-controls.png)

| 操作 | 方法 |
|---|---|
| AIと会話する | **AIボタンを押して話し、離す**と送信。設定済みなら「Hey Muse」でも開始できます。 |
| 本体設定を開く | ホームを左へスワイプ。右へスワイプすると戻ります。 |
| 背景を変える | 左下の背景アイコンをタップ。9種類を順番に切り替えます。 |
| サングラスを変える | 背景の右隣をタップ。7色から切り替えます。アイコンは次に切り替わる色です。 |
| 表示画像を変える | **「表示画像」**で、キャラクター→追加画像3枚→24秒ごとの自動切り替えを選びます。背景・サングラス操作で従来表示に戻ります。 |
| ニュースを聞く | **「ニュース」**から種類を選びます。 |
| 写真を見る | ニュースの右隣のフォルダアイコンをタップします。 |
| バージョンを見る | ホーム左上に実行中のビルドバージョンを小さく表示します。 |

### ニュース・天気・運行情報

ニュースメニューには、次の10項目があります。

**ニュース速報／AIニュース／芸能ニュース／経済ニュース／地方ニュース／京都サンガニュース／天気予報／電車運行情報／その他／設定**

- **地方・天気：** 初期地域は神奈川県川崎市。天気は気象庁の神奈川県東部の予報を使用します。
- **設定：** 見出し件数（1〜3件）、地域、読み上げ方法を変更できます。読み上げの設定は会話と共通です。
- **その他：** スポーツ、科学・文化、国際ニュースを選べます。
- **電車運行情報：** 田園都市線向けに、東急公式の運行情報を開くQRを表示します。スマホで読み取って確認します。

ニュースはNHK・ITmedia・Yahoo!・GoogleニュースのRSS、天気は気象庁のデータを直接取得します。会話AIによる文章生成を介さず、取得した見出し・予報を読み上げます。取得に失敗した場合はエラーを表示します。

### カメラで説明・写真を保存する

![撮影・10秒間の写真表示・写真フォルダでの閲覧と削除の流れ](docs/images/camera-album.png)

1. **電源を切ってから**、付属カメラを画面正面から見て**左側の拡張スロット**に装着します。
2. 通常起動し、Wi-FiとOpenAI APIキーを設定します。
3. ホームの **「カメラ」** をタップ。「何が見える」「カメラで説明」と話して開始することもできます。
4. 撮影画像を本体へ保存し、約10秒間表示して元の背景に戻ります。説明は字幕と、選択中のTTSで返します。
5. 写真フォルダの **「新しい画像／古い画像」** で移動し、**「閉じる」** でホームへ戻ります。閲覧中は10秒で閉じません。
6. **「削除」→「削除する」** で現在の写真を削除できます。**「元に戻す」** で取り消せます。

会話AIがMuseでも、ホームのカメラ機能による画像説明には **OpenAI** を使用します。撮影画像はOpenAIへ送信され、本体の `/nand/data/photos/` にもJPEGで保存されます。

削除は同じ保存領域の `.trash` への移動です。取り消せますが、完全消去や容量の解放は行いません。

## 現在の対応範囲

- 本体ファームウェア：**v2.2.2**。カメラのハードウェアリセットと設定再適用を修正し、実機で撮影・保存・一覧閲覧後の再撮影を確認しています。
- Mac用ツール：**v1.0.2**。USB通信・自動検出・GUI・キーチェーン保存に対応。設定画面はこのMac内の `127.0.0.1` で動作します。
- 電車運行情報はQR表示まで。本体による運行状況の取得・読み上げは未対応です。
- この公開版は動画ファイルの追加・MP4再生、VOICEVOXによる読み上げには未対応です。

## 困ったとき

| 症状 | 確認すること |
|---|---|
| Mac用ツールのダウンロード先が分からない | このページ上部の **「Mac用USBセットアップツール（ZIP）」** をダウンロードしてください。 |
| `.command`が開かない | Python 3.9以降を確認。展開フォルダで `python3 mosaico_usb_setup.py` を実行する方法もあります。 |
| USBで本体が見つからない | データ対応ケーブル、通常起動、Mosaicoが1台だけ接続されていることを確認します。ほかのGateway・開発ツールは終了してください。 |
| USBで保存できない | 本体v1.9.0以降が必要です。最新版へ更新し、キャラクター画面で再試行します。 |
| SDKトークンを保存しても会話できない | Wi-Fi接続とスマホのMuseアプリ側のデバイス登録・認証を確認します。 |
| 字幕は出るが無音 | スピーカー有効化・音量・読み上げの選択・対応するTTSのAPIキーを確認します。 |
| カメラから画像が届かない | v2.2.2以降へ更新。改善しない場合は電源・USBを切って10秒後に通常起動してください。 |
| 起動を繰り返す | まず充電・USB給電を確認します。低残量時の報告がありますが、原因は未確定です。再発する場合は画面と発生時の操作を記録してください。 |

## ソースからビルドする

ESP32-S31対応のESP-IDF（検証済みcommit：`7b9cc1ac`）を有効にした環境で実行します。Pythonの `cryptography` が必要です。

```sh
bash rebuild.sh
python3 verify.py
```

出力は `esp32/build/Muse-Gadget-Mosaico-v2.2.2.irisfw` です。ビルド済みファイルを使う場合、この手順は不要です。

Mac用ZIPを再生成する場合：

```sh
python3 tools/build_mac_usb_setup.py
```

## ライセンス

アプリは [LICENSE](LICENSE) を参照してください。Mac用ツールの同梱ライブラリは [THIRD_PARTY_NOTICES.md](mac-usb-setup/THIRD_PARTY_NOTICES.md) に記載しています。
