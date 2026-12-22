# Kinako — 桌面上会聊天的小伙伴

[日本語](README.md) · [English](README.en.md) · [简体中文](README.zh-CN.md)

![明亮房间里挥手的Kinako：会聊天，会播报](images/cover-zh.png)

*主图为AI生成的宣传插画，并非实机照片或应用截图。本文介绍公开固件 **v2.2.2**，该版本的设备界面为日语。*

**聊聊天，看看照片，听听今天的新闻。**

让毛茸茸的Kinako成为你的ESP-Mosaico桌面伙伴。在480×480触摸屏上，与AI语音交流、了解照片内容、收听新闻与天气，还能切换背景和太阳镜。

## ✨ Kinako能做什么？

| 功能 | 内容 |
|---|---|
| 💬 语音聊天 | 对话AI可选Muse或ChatGPT，两种模式的语音识别均使用Muse。 |
| 🔊 语音回复 | 可选Google Cloud TTS、OpenAI TTS或仅字幕。 |
| 📷 照片解说 | 使用附带摄像头拍照，由OpenAI说明画面内容。 |
| 🖼 本地相册 | 保存、浏览、删除照片，并撤销删除。 |
| 📰 新闻与天气 | 直接获取新闻标题与预报，再通过所选TTS朗读，无需AI生成摘要。 |
| 🕶 切换外观 | 9种背景、7种太阳镜、3张附加图片，以及每24秒自动切换。 |
| 🔌 Mac USB设置 | 在Mac上输入Wi-Fi、令牌和API密钥，可选择保存到macOS钥匙串。 |

## 🚀 三步开始

1. **安装应用。** [下载固件v2.2.2](https://github.com/2ndarystorage/muse-gadget-mosaico/raw/refs/heads/main/releases/Muse-Gadget-Mosaico-v2.2.2.irisfw)。通过USB-C数据线连接，按住AI按钮开机进入 **Vibe Mode**，在ESP-Mosaico Vibe的 **System Update** 中选择`.irisfw`文件。
2. **通过Mac设置。** [下载Mac USB设置工具v1.0.1](https://github.com/2ndarystorage/muse-gadget-mosaico/raw/refs/heads/main/downloads/Mosaico-USB-Setup-Mac-v1.0.1.zip)，解压并保留整个文件夹。在Mosaico正常启动后，打开 **`Mosaico-USB-Setup.command`**，输入Wi-Fi和所需密钥，保存到设备。Mac需安装 **Python 3.9及以上**。还需在手机Muse应用中注册并认证设备。
3. **开始聊天。** 按住AI按钮说话，松开后发送。也可在设置中启用“Hey Muse”唤醒词。

[Mac设置详细指南（日语）](../../mac-usb-setup/Getting-Started.md)

## 👆 日常使用

在主页**向左滑动**打开设置，向右滑动返回。可选择对话AI与TTS。左下角按钮可切换背景和太阳镜；“表示画像”可选择附加图片或自动轮播。

**摄像头：** 先关机，再将附带摄像头安装在**正面看去的左侧扩展槽**。设置Wi-Fi和OpenAI API密钥后，点击主页“カメラ”。照片会保存到本机，显示约10秒后回到原背景。新闻旁的文件夹可打开相册。删除会将照片移至回收区，可撤销，但不会彻底删除或释放容量。

**即使对话AI选Muse，照片解说仍使用OpenAI。** 照片会发送给OpenAI，并保存在设备上。

**新闻：** 可选择速报、AI、娱乐、经济、地方、京都Sanga、天气、列车信息、其他及设置。当前新闻来源与默认内容为日语。地方默认区域为神奈川县川崎市，天气采用神奈川县东部预报。**列车信息显示通往东急官方田园都市线运行信息的二维码**，不在设备上获取或朗读实时运行状态。

![聊天、摄像头、新闻与USB设置的日语说明卡片动画](images/quick-tour.gif)

*GIF为日语说明卡片轮播，并非实机屏幕录像。*

## 🎒 需要准备

ESP-Mosaico、USB-C**数据线**、可联网的Wi-Fi、手机Muse应用与[Muse SDK令牌](https://gadgets.muse.ai/settings/sdk-tokens)。使用ChatGPT、照片解说或OpenAI TTS时需自行准备OpenAI API密钥；使用Google语音时需Google Cloud TTS密钥。拍照需摄像头，Mac USB工具需Mac与Python 3.9以上。

发布包不含密钥。云服务费用以各自账户的使用条款为准。ChatGPT订阅与OpenAI API计费是分开的。音频与图片的发送目标取决于所使用的功能。

## 💡 遇到问题？

- 有字幕但没声音：检查扬声器、音量、TTS选项及对应密钥。
- USB找不到设备：确认正常启动、数据线，仅连接一台Mosaico，并关闭其他Gateway或开发工具。
- Muse未连接：检查Wi-Fi、SDK令牌和手机Muse中的设备注册与认证。
- 摄像头无响应：使用v2.2.2或更新版本；必要时断开电源与USB，等待10秒后正常启动。

[完整操作说明与限制](../../README.md)

公开版v2.2.2尚不支持任意MP4播放、VOICEVOX或日英中设备界面切换。本文的中文翻译不代表这些开发中的功能已发布。
