# Mosaico掲載用素材

このフォルダは、Mosaicoのアプリ紹介・ダウンロードページへ転載するための原稿と画像です。GitHubへの公開と、Mosaicoサイトへの反映は別の作業です。

**[v2.3.0-beta2のIDEA公開用ZIP・形式の違い・登録手順](Package-Formats.md)** も用意しています。ZIPは公式ツールで検査済みですが、本番サイトの一括取込は未確認です。

## 掲載項目

| 項目 | 推奨内容 |
|---|---|
| アプリ名 | Kinako — Muse Gadget for ESP-Mosaico |
| 日本語の短い説明 | おしゃべりも、お知らせも。きなこと一緒。AI会話・カメラ解説・ニュース読み上げを楽しめる、デスクの小さな相棒。MacからUSBで初期設定できます。 |
| English summary | Meet Kinako, your little desk companion for ESP-Mosaico. Talk with AI, explore camera photos, and listen to news and weather. Set up Wi-Fi and keys over USB from your Mac. |
| 中文简介 | Kinako，你的ESP-Mosaico桌面小伙伴。语音聊天、照片解说、新闻与天气朗读，还能在Mac上通过USB设置Wi-Fi和密钥。 |
| 対応ファームウェア | 公開版 v2.2.2 |
| 添付ツール | Mosaico-USB-Setup-Mac-v1.0.1.zip |

## 原稿

- [日本語](README.md)
- [English](README.en.md)
- [简体中文](README.zh-CN.md)

原稿をコピーする場合、相対リンクはGitHub上のファイルの絶対URLへ置き換えてください。画像URLは下記一覧で確認できます。掲載先でGIFが動かない場合は静止PNGを使えます。

## カバー・説明画像

| 素材 | ファイル |
|---|---|
| 日本語メインカバー | [cover-ja.png](images/cover-ja.png) |
| 英語メインカバー | [cover-en.png](images/cover-en.png) |
| 中国語メインカバー | [cover-zh.png](images/cover-zh.png) |
| 文字なし背景付ききなこ | [kinako-room-hero.png](images/kinako-room-hero.png) |
| 操作カードのGIF | [quick-tour.gif](images/quick-tour.gif) |
| 会話 / カメラ / ニュース / USB設定 | [guide-01.png](images/guide-01.png) / [guide-02.png](images/guide-02.png) / [guide-03.png](images/guide-03.png) / [guide-04.png](images/guide-04.png) |

画像の絶対URLの共通部分：`https://raw.githubusercontent.com/2ndarystorage/muse-gadget-mosaico/main/docs/mosaico-store/images/`

メイン画像はAI生成の紹介用イラスト、操作画像は説明図です。実機スクリーンショットとして掲載しないでください。公開版未対応の動画・VOICEVOX・言語切り替えは対応機能として載せません。実機キャプチャGIFは別途検証・撮影が必要です。

## ファイル名の変更（ツール v1.0.1）

| 従来名 | 現在名 |
|---|---|
| MosaicoをUSBでセットアップ.command | Mosaico-USB-Setup.command |
| Google-TTSキーを設定.command | Set-Google-TTS-Key.command |
| OpenAIキーを設定.command | Set-OpenAI-Key.command |
| Museトークンを設定.command | Set-Muse-Token.command |
| はじめに.md | Getting-Started.md |
| サングラスとヘッドフォン.png | sunglasses-and-headphones.png |
| 背景バリエーション.png | background-variations.png |
| VOICEVOX導入案.md | VOICEVOX-Integration-Plan.md |

Mac用ZIP v1.0.1とREADMEは新しい名前に統一しています。既に公開済みのv1.0.0 ZIPは、以前の配布内容を保持するためそのまま残しています。
