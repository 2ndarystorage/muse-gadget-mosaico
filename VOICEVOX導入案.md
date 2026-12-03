# VOICEVOXをMosaicoで使う案

今回のv1.8.0にはVOICEVOXエンジンの組み込み・インストールは含めていません。Mac上でVOICEVOXを動かし、Mosaicoから同じWi-Fi経由で音声を取得する構成が適しています。現時点のMacにはVOICEVOXアプリ・起動中エンジンは確認できませんでした。ffmpegは導入済みです。

## 構成

Mosaicoの読み上げテキスト → Macの変換サービス → VOICEVOX Engine → WAV → ffmpegでMP3変換 → Mosaicoの既存MP3再生。

VOICEVOX EngineのAPIは、POST /audio_query?text=...&speaker=... で読みを作り、返されたJSONをPOST /synthesis?speaker=...へ渡してWAVを取得します。今のMosaicoアプリはMP3を受け取るため、Mac側で変換すれば既存の音量調整・字幕・中断処理を利用できます。

## 導入時に追加するもの

1. Mac版VOICEVOXを公式から導入し、使う話者を選ぶ。
2. エンジンはMac内部だけで待ち受け、Mosaico向けの変換サービスだけをLAN上に公開する。インターネットには公開しない。
3. Mosaicoの「読み上げ」にVOICEVOXを追加し、Macのアドレス・話者IDをUSBで保存できるようにする。
4. Macがスリープ中・エンジン停止中の場合のエラー表示を追加する。
5. 話者名を設定画面に表示し、音声の利用・公開時は必要なクレジットを付ける。

## 利用条件

VOICEVOXのソフトウェア規約では商用・非商用とも利用可能です。VOICEVOX使用が分かるクレジットが必要で、音声ライブラリごとの規約も別途適用されます。例として「VOICEVOX:ずんだもん」と表記します。配信・公開に使う前に、その話者の最新規約を確認してください。

ローカルエンジンで合成する構成では、Google/OpenAIのTTS APIは呼びません。Macの稼働とMosaicoとのLAN接続は必要です。

## 公式資料

- https://voicevox.hiroshiba.jp/
- https://voicevox.hiroshiba.jp/term/
- https://voicevox.hiroshiba.jp/qa/
- https://github.com/VOICEVOX/voicevox_engine
- https://voicevox.github.io/voicevox_engine/api/
