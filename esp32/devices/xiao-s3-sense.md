# XIAO ESP32S3 Sense camera, microphone and speaker

This board profile adds an OV5640 still camera, the onboard PDM microphone and a MAX98357A I2S amplifier to Meta's Muse Gadget SDK. It retains the home-network tunnel and `camera.capture`.

## Wiring

Disconnect power before wiring. Verify your amplifier module's labels.

| XIAO | MAX98357A |
|---|---|
| 3V3 | VIN/VDD |
| GND | GND |
| D0 / GPIO1 | BCLK |
| D1 / GPIO2 | LRC/LRCLK/WS |
| D3 / GPIO4 | DIN |

Connect a suitable passive speaker between the amplifier's SPK+ and SPK−. Do not connect either speaker output to GND. Check the module's onboard supply capacitors and SD/MODE pull-up against its schematic. No resistor between DIN and LRC is required. Microphone DATA=GPIO41 and CLK=GPIO42; speaker TX uses I2S1 while PDM RX uses I2S0.

## Build and flash

Use ESP-IDF v6.0.3, as described in [the ESP32 README](../README.md). From `esp32/` after activating the IDF environment:

```sh
IDF_TARGET=esp32s3 SDKCONFIG_DEFAULTS='sdkconfig.defaults;devices/sdkconfig.xiao-s3-sense-local' idf.py -B build-xiao-call build
IDF_TARGET=esp32s3 SDKCONFIG_DEFAULTS='sdkconfig.defaults;devices/sdkconfig.xiao-s3-sense-local' idf.py -B build-xiao-call -p PORT flash
```

A fresh build directory is required when changing defaults/overlays. Obtain your own Muse SDK token and pair through the Muse app. Never commit tokens, generated sdkconfig files, full-flash backups or captured images.

## Google Cloud TTS

1. Create/select a Google Cloud project and link a billing account.
2. Enable Cloud Text-to-Speech API.
3. Create an API key and restrict it to Cloud Text-to-Speech API.
4. With the XIAO connected over USB, run `python3 tools/xiao_set_google_tts_key.py` from `esp32/`. The Python environment needs pyserial. Input is hidden. The tool stores the key on the board and restarts it.

Use `--status` to check whether a key is stored, or `--replace` to replace it. `>google_tts_status` on the serial console reports only configured/not_configured. The key resides in device NVS; the current profile does not enable NVS encryption. Treat the board and flash backups as private. Never paste the key into chat or commit it.

Hold BOOT while speaking, then release. Muse transcribes the note and answers in its app; the XIAO sends the reply text to Google and plays the generated audio. Mac is needed for configuration only. Google API billing/quota applies. Default voice: `ja-JP-Standard-A`, LINEAR16, mono 16 kHz.

`main/xiao_tts.c` owns queueing; `main/xiao_tts_google.c` owns Google authentication, synthesis, decoding and PCM submission. To add another service, implement a provider and update its selection in the queue module; no camera or microphone driver changes are needed. There is no runtime provider selector yet.

## Verification and limits

Confirmed on one OV5640-equipped unit: 1600×1200 JPEG capture, Muse image retrieval, microphone notes with app text replies, two speaker test tones, and Google TTS reply playback. The final speech/image results were user-confirmed; a firmware build alone is not this evidence.

Other camera modules, autofocus, video, long-answer handling and simultaneous camera/voice operation remain unverified. Still capture is on demand; there is no video stream. The current SDK's automatic-caption text buffer limits each spoken message to approximately 1023 UTF-8 bytes, and the Google response is capped at 1800 KiB. A long answer may be shortened or fail to synthesize; app text remains available. No automatic request retries are made.

The experimental live-call mode is included (short BOOT tap), but the tested Muse endpoint returned HTTP 404 with zero audio frames. It is not a verified speech-output path. Use hold-to-send voice notes and Google TTS.

Local serial diagnostics: `>speaker_test` plays two short tones; `>camera_test` explicitly captures a JPEG and emits base64 `@camera_data` chunks, ending with `@camera_test ok`. Captured-image output is private. `>voice_call_test` is a live-call diagnostic and can activate the microphone; it is not needed for normal use.

Camera pins follow [Seeed documentation](https://wiki.seeedstudio.com/xiao_esp32s3_camera_usage/). The Espressif camera-driver revision is pinned in `main/idf_component.yml`. [Google Cloud TTS API reference](https://docs.cloud.google.com/text-to-speech/docs/reference/rest/v1/text/synthesize).

## Experimental Hey Muse activation (local implementation)

The XIAO profile enables `CONFIG_XIAO_WAKEWORD_ENABLE`. The device runs the SDK's embedded Hey Muse detector on the onboard microphone. Say “Hey Muse”, wait for the louder single start beep, then promptly ask your question; the start cue/capture is delayed by an additional 500 ms after detection, and approximately 1700 ms of silence ends the recording. A two-note end cue sounds after the microphone stops. No speech within approximately 2.5 seconds cancels it, and speech capture is capped at 15 seconds. Audio is buffered on the board and uploaded only after the capture completes. The adjusted recording path keeps the settled microphone running across the 120 ms start beep and discards queued cue samples before recording the question, to avoid a PDM restart transient and cue upload. It is also stopped while a reply is synthesized/played. BOOT hold-to-talk remains available.

Local USB controls: `>wake` reports listening/ready/detection count, `>wake.off` stops wake listening, and `>wake.on` starts it. This setting is RAM-only; reboot restores listening because this profile explicitly enables it. Detection is local, but a detection followed by speech can send that audio to Muse. Continuous microphone/model operation increases power use.

Build/flash using a fresh `-B build-xiao-wake` directory with the same target/defaults arguments above. The compiled firmware was installed, and model readiness plus ongoing inference and network connectivity were observed. The user confirmed that saying Hey Muse without touching BOOT produced a spoken reply through Google TTS and the external speaker. Long-term false-trigger rates, distance/noise performance and long replies remain unverified.

The USB command `wake_chime_test` plays the same acknowledgement sound without requiring wake detection. `speaker_test` retains the two-tone wiring check.

2026-11-22: acknowledgement firmware flashed; the user confirmed hearing both the wake beep and the subsequent spoken Muse response on the external speaker.

The e-paper build exposes `epaper_test` over USB for a Japanese text display check and `epaperReady` in `/v1/status`. Oversized newest replies show their opening lines instead of an empty body.

The wake-capture profile adds a 500 ms pre-cue delay and uses a 1700 ms trailing-silence threshold. Other boards retain the shared wake core defaults.

2026-11-22: the timing build was installed; the user confirmed the additional 500 ms start delay and 1700 ms silence endpoint matched the requested timing.

Long spoken replies are paginated on the e-paper panel with page numbers. Playback-frame markers drive updates, and the final page stays visible until a new recording. The USB command `epaper_speech_test` runs a fixed three-page speech/display test using the configured TTS service.

Muse `camera.capture` and the iPhone companion share the UXGA capture path with vertical flip. A voice request to photograph and read the printed box text was verified by the user, including transcript display before the reply. The latest normal view starts at the newest user utterance at the top; Japanese waiting/speaking labels track audio playback.

The e-paper top-left clock shows JST as `MM/DD(曜日) HH:MM:SS`, synchronized by SNTP after Wi-Fi obtains an IP address. It partially refreshes the seconds each second, shows `--/--(-) --:--:--` before synchronization, and keeps the conversation state on the second header row.

Conversation, speech-page and status changes use partial updates bounded to changed pixels in separate clock/status/body bands. Full refresh is reserved for startup, recovery and periodic clock ghosting cleanup.

Wake recording ends after at least 1700 ms of continuous unvoiced audio AND 1700 ms on the monotonic clock, then stops the mic and plays the end cue. New voiced audio resets both silence measurements. The existing no-speech timeout, BOOT takeover and capture cap remain active.

Add another 2.4GHz Wi-Fi network from macOS with:

```sh
~/.espressif/python_env/idf5.4_py3.11_env/bin/python tools/xiao_add_wifi.py
```

The local dialogs collect the SSID and masked password without writing them to files/logs. USB saves the network while maintaining the existing connection. Saved networks are used on the next boot or reconnect. Use `--check` to check firmware support without opening dialogs.

After speech starts, wake recording uses a lower continuation RMS threshold (128 versus 512 at onset) so quiet syllables reset the 1700ms silence window. The user confirmed recording no longer ends mid-speech and the end-cue timing is appropriate.

2026-11-23: native macOS dialogs successfully added a Wi-Fi profile over USB, with device-side read-back verification. Connection to that additional network has not been separately verified. Related host checks: 131 passed.

USB e-paper PNG capture is available with `tools/xiao_capture_epaper.py OUTPUT.png --wait 30`. `--demo` replaces the conversation with the Japanese display test. It exports the last completed display image, rather than an optical photograph; USB opening can reset this board, so wait before capturing. See the illustrated operating guide in the repository README.

## BLE text-to-speech companion

The existing XIAO Muse iPhone app includes a BLE reading tab. Scan for the gadget, connect, enter text (up to 3000 UTF-8 bytes) and send. Google TTS runs on the ESP32, so the ESP32 still needs Internet access. The phone does not need HTTP/LAN access to send text over BLE.

The advertised setup service remains `7fdd3d1c-38ea-46cf-8b46-314ecf5f240c`. Discover companion service `4d475342-0001-4000-8000-6c696e6b6267`: encrypted write characteristic `...0004...` accepts BEGIN/DATA/COMMIT frames; encrypted read/notify characteristic `...0005...` returns `jobid:accepted`, `speaking`, `done` or `failed`. The payload begins with the existing 64-byte device token, then UTF-8 text. Token/text are not logged. Disconnect discards an incomplete transfer. No automatic retry duplicates accepted speech.

The XIAO profile enables persistent NimBLE (two connection slots required by SDK validation). To retain room for the existing Muse VM lookup, `SPIRAM_FETCH_INSTRUCTIONS`, `SPIRAM_RODATA` and `HOMEHUB_SETUP_TASKS_IN_PSRAM` are enabled together. This uses the SDK's guarded helper-task allocation rather than moving NVS-writing stacks into PSRAM without cache support.

2026-11-23: device and existing iPhone app were built and installed. Host checks: 151 passed plus 6 helper-task/framing checks; iOS: 8 passed. The first persistent-BLE boot lacked an 8KB internal block for Muse VM lookup. The guarded PSRAM setup-task configuration resolved it: HTTP status then reported Wi-Fi/Muse/e-paper all ready, with about 20KB internal RAM free. The initial phone attempt failed during TTS after text reception. See the final validation below.

Final validation: e-paper buffers/history/snapshots were moved to PSRAM and `SPIRAM_MALLOC_ALWAYSINTERNAL=512` preserves internal memory for BLE, audio DMA and task stacks. The physical iPhone UI test then passed discovery, encrypted connection, Japanese text entry, transfer and the completion display. Device logs recorded `accepted`, `speaking`, `done` and Google PCM sent to the player. This confirms digital delivery/playback, rather than an independent acoustic recording of the speaker. Camera capture 3/3 passed (2.79–2.85s), with 20 concurrent health polls, zero failures and a 0.53s maximum. Muse voice/control/tunnel connections stayed up; idle internal free memory is about 32KB (largest block 16KB). Host tests: 157; iOS unit tests: 8; physical iPhone UI test: 1.

The iPhone BLE send button is fixed above the tab bar/keyboard, with inline progress and reasons for disabled input. Validation errors also update the visible status; stale or unprepared BLE sends no longer return silently. iOS validation: 10 unit tests passed and the physical iPhone UI test passed without scrolling to reveal the send button while the keyboard was visible.
