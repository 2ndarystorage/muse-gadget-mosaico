#!/usr/bin/env python3
"""Set the device key through ESP-Iris without secrets in argv or files."""
import argparse
import base64
import contextlib
import getpass
import io
import json
import os
from pathlib import Path
import subprocess
import sys

DEVICE_ID = "4553502d4952495301001c2904d122f6"
DEFAULT_TOOLS = Path.home() / "Mosaico_HFP_A2DP"
if not (DEFAULT_TOOLS / "mosaico.py").is_file():
    DEFAULT_TOOLS = Path.home() / "Documents/Codex/2026-11-27/es/outputs/ESP-Mosaico-HFP-Gateway"


def valid_key(key):
    return 1 <= len(key) <= 255 and all(0x21 <= ord(c) <= 0x7e for c in key)


def check_device(identity):
    if identity.get("board_id") != "esp-mosaico" or not identity.get("endpoint", "").startswith("usb:"):
        raise RuntimeError("USB接続のESP-Mosaicoを確認できませんでした。")
    if identity.get("firmware_mode") != "normal" or identity.get("project_name") != "muse-gadget":
        raise RuntimeError("本体がVibe Modeまたは別のアプリで起動しています。AIボタンを押さずに電源を入れ直し、キャラクターの画面が出てから、このツールをもう一度開いてください。")


def prompt_key(cli=False, provider="google"):
    label = "Muse SDKトークン" if provider == "muse" else "OpenAI" if provider == "openai" else "Google Cloud TTS"
    if cli:
        return getpass.getpass(label + " APIキー（非表示）: ").strip()
    # The key is returned only through a pipe, never an osascript argument.
    script = '''tell application "System Events"
activate
set r to display dialog "PROVIDERのAPIキーを貼り付けてください。USB接続したMosaicoへ保存します。" default answer "" with hidden answer buttons {"キャンセル", "保存"} default button "保存"
return text returned of r
end tell'''
    script = script.replace("PROVIDER", label)
    result = subprocess.run(["/usr/bin/osascript", "-e", script], capture_output=True, text=True)
    if result.returncode:
        return None
    return result.stdout.strip()


def invoke(main, tool_root, args):
    capture = io.StringIO()
    with contextlib.redirect_stdout(capture), contextlib.redirect_stderr(capture):
        result = main(["--json", "iris", *args], tool_root=tool_root)
    if result:
        raise RuntimeError("USB通信に失敗しました。接続を確認してください。Museトークンの送信には本体v1.7.0以降が必要です。")
    return json.loads(capture.getvalue())


def main_entry():
    parser = argparse.ArgumentParser(description="USBでMosaicoにGoogle TTSキーを保存")
    parser.add_argument("--tool-root", type=Path, default=DEFAULT_TOOLS)
    parser.add_argument("--device-id", default=DEVICE_ID)
    parser.add_argument("--provider", choices=["google", "openai", "muse"], default="google")
    parser.add_argument("--status", action="store_true", help="設定済みかだけ確認")
    parser.add_argument("--cli", action="store_true", help="ダイアログの代わりに非表示の端末入力")
    args = parser.parse_args()
    tool_root = args.tool_root.resolve()
    if not (tool_root / "mosaico.py").is_file():
        raise RuntimeError("Mosaicoツールが見つかりません。--tool-rootでmosaico.pyのあるフォルダを指定してください。")
    workspace_root = tool_root
    pinned = tool_root / "submodule/esp-mosaico-utils/mosaico-tools"
    if (pinned / "tools/mosaico_cli/cli.py").is_file():
        tool_root = pinned
    sys.path.insert(0, str(tool_root / "tools"))
    from mosaico_cli.cli import main
    os.chdir(workspace_root)
    target = ["--device-id", args.device_id]
    identity = invoke(main, tool_root, ["device-status", *target])["device"]
    check_device(identity)
    if args.status:
        result = invoke(main, tool_root, ["rpc", "0x4d41", "1", *target])
        data = json.loads(base64.b64decode(result["response"]["payload_base64"]))
        field = "muse_configured" if args.provider == "muse" else "openai_configured" if args.provider == "openai" else "tts_configured"
        print(("Muse" if args.provider == "muse" else "OpenAI" if args.provider == "openai" else "Google TTS") + "キー: " + ("設定済み" if data.get(field) else "未設定"))
        return 0
    key = prompt_key(args.cli, args.provider)
    if key is None:
        print("キャンセルしました。")
        return 0
    if args.provider == "muse" and not (len(key) == 48 and key.startswith("mgst_") and all(c.isalnum() or c in "_-" for c in key)):
        raise RuntimeError("MuseのSDKトークン形式を確認してください。")
    if not (valid_key(key) if args.provider == "google" else 1 <= len(key) <= 511 and all(0x21 <= ord(c) <= 0x7e for c in key)):
        raise RuntimeError("APIキーを確認してください。空欄・空白・全角文字は使用できません。")
    # Call CLI in this process: payload never appears in OS process arguments.
    result = invoke(main, tool_root, ["rpc", "0x4d41", "5" if args.provider == "muse" else "4" if args.provider == "openai" else "3", *target, "--payload-hex", key.encode("ascii").hex()])
    key = None
    ack = json.loads(base64.b64decode(result["response"]["payload_base64"]))
    if ack.get("saved") is not True:
        raise RuntimeError("本体への保存を確認できませんでした。")
    print(("Muse" if args.provider == "muse" else "OpenAI" if args.provider == "openai" else "Google TTS") + "のAPIキーをMosaicoに保存しました。Museトークンの場合は本体が再起動します。設定画面で使用先を選んでください。")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main_entry())
    except KeyboardInterrupt:
        print("キャンセルしました。")
        raise SystemExit(130)
    except Exception as error:
        # Never display exception details that could contain a credential.
        print(str(error) if type(error) is RuntimeError else "設定できませんでした。USB接続とツールを確認してください。", file=sys.stderr)
        raise SystemExit(1)
