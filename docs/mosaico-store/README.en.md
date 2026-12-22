# Kinako — a little companion for your desk

[日本語](README.md) · [English](README.en.md) · [简体中文](README.zh-CN.md)

![Kinako waves hello in a bright room: your little desk companion](images/cover-en.png)

*AI-generated promotional illustration, not a device photograph or app screenshot. This guide describes public firmware **v2.2.2**. Its on-device interface is Japanese.*

**Talk a little. Discover something. Catch up on your day.**

Kinako turns your ESP-Mosaico into a friendly voice companion with a 480×480 touchscreen. Chat with AI, ask about a camera photo, listen to news and weather, and change Kinako’s look.

## ✨ What can Kinako do?

| Feature | How it works |
|---|---|
| 💬 Voice chat | Choose Muse or ChatGPT for conversation. Speech recognition uses Muse in either mode. |
| 🔊 Spoken replies | Choose Google Cloud TTS, OpenAI TTS, or captions only. |
| 📷 Camera descriptions | Capture a photo with the included camera; OpenAI describes what is in it. |
| 🖼 Photo album | Save, browse, delete, and undo deletion of photos on the device. |
| 📰 News and weather | Fetch feed headlines and forecasts directly, without AI-generated summaries, then read them using your selected TTS. |
| 🕶 A fresh look | Nine backgrounds, seven sunglasses styles, and three additional images with a 24-second automatic cycle. |
| 🔌 USB setup on Mac | Enter Wi-Fi, tokens, and API keys on your Mac. Optionally remember them in macOS Keychain. |

## 🚀 Three steps to get started

1. **Install the app.** [Download firmware v2.2.2](https://github.com/2ndarystorage/muse-gadget-mosaico/raw/refs/heads/main/releases/Muse-Gadget-Mosaico-v2.2.2.irisfw). Connect a USB-C data cable, hold the AI button while powering on to enter Vibe Mode, and select the `.irisfw` using **System Update** in ESP-Mosaico Vibe.
2. **Set it up from your Mac.** [Download Mac USB Setup v1.0.1](https://github.com/2ndarystorage/muse-gadget-mosaico/raw/refs/heads/main/downloads/Mosaico-USB-Setup-Mac-v1.0.1.zip), extract the ZIP, and open **`Mosaico-USB-Setup.command`** while Mosaico is running normally. Enter Wi-Fi and the keys you need, then save over USB. Requires **Python 3.9+**; keep the extracted folder together. Register/authenticate the device in the Muse phone app too.
3. **Say hello.** Hold the AI button while speaking, then release to send. You can also enable the “Hey Muse” wake word in settings.

[Detailed Mac setup guide (Japanese)](../../mac-usb-setup/Getting-Started.md)

## 👆 Everyday controls

Swipe **left** from home to open settings; swipe right to return. Select your conversation AI and TTS there. Tap the background or sunglasses buttons at the bottom left to change the look. “表示画像” selects the additional images or automatic cycling.

**Camera:** power off before attaching the included camera to the **left expansion slot, viewed from the front**. Configure Wi-Fi and an OpenAI API key. Tap “カメラ” on home. A captured image is saved, shown for about ten seconds, then the home background returns. The folder next to News opens saved photos. Deletion moves a photo to trash and can be undone; it does not permanently erase it or reclaim storage.

**Camera descriptions always use OpenAI, even when Muse is selected for conversation.** Photos are sent to OpenAI and also saved on the device.

**News:** choose breaking news, AI, entertainment, economy, local news, Kyoto Sanga, weather, train information, other topics, or settings. Sources and default content are Japanese. The default local area is Kawasaki, Kanagawa; the weather forecast is for eastern Kanagawa. **Train information displays a QR link to Tokyu’s official information for the Den-en-toshi Line.** It does not fetch or read service status on the device.

![Animated illustrated guide: chat, camera, news and Mac setup, in Japanese](images/quick-tour.gif)

*The GIF cycles through illustrated instruction cards in Japanese. It is not a device screen recording.*

## 🎒 What you need

ESP-Mosaico, a USB-C **data** cable, internet-connected Wi-Fi, the Muse phone app, and a [Muse SDK token](https://gadgets.muse.ai/settings/sdk-tokens). Use your own OpenAI API key for ChatGPT, camera descriptions, or OpenAI TTS; use a Google Cloud TTS key for Google speech. The camera module is needed for photos; Mac setup requires a Mac with Python 3.9+.

Keys are not included. Cloud services may charge according to your own accounts. A ChatGPT subscription and OpenAI API billing are separate. Audio/image destinations depend on the feature you use.

## 💡 Need a hand?

- Captions but no sound: check speaker, volume, TTS selection, and the corresponding API key.
- USB device not found: use normal boot and a data cable, connect one Mosaico, and close other Gateways/development tools.
- Muse not connected: check Wi-Fi, SDK token, and registration/authentication in the Muse phone app.
- Camera not responding: use v2.2.2 or newer; if necessary, disconnect power and USB for ten seconds before normal boot.

[Full documentation and limitations](../../README.md)

Public v2.2.2 does not support arbitrary MP4 playback, VOICEVOX, or switching the device interface between Japanese, English, and Chinese. This translated page does not imply those features are released.
