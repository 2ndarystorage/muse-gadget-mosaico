"""Set a Claude or DeepSeek API key over USB after checking firmware support."""
import argparse
import json
import sys
import tkinter as tk
from tkinter import simpledialog

from mosaico_usb_transport import Connection


def run(provider):
    name = {"claude": "Claude", "deepseek": "DeepSeek"}[provider]
    configured = provider + "_configured"
    with Connection() as device:
        identity = device.identity
        if (identity["board_id"], identity["project_name"], identity["firmware_mode"]) != (
            "esp-mosaico", "muse-gadget", "normal"
        ):
            raise RuntimeError("Muse Gadgetを通常起動してから、もう一度実行してください。")
        status = device.rpc(8, b'{"op":"status"}')
        if not isinstance(status.get(configured), bool):
            raise RuntimeError(f"先に{name}対応ファームウェアをインストールしてください。")

        window = tk.Tk()
        window.withdraw()
        try:
            key = simpledialog.askstring(
                "Muse Gadget", f"{name} APIキーを入力してください。", show="*", parent=window
            )
        finally:
            window.destroy()
        if key is None:
            print("キャンセルしました。")
            return
        if not 1 <= len(key) <= 511 or any(not 0x21 <= ord(c) <= 0x7E for c in key):
            raise RuntimeError("APIキーの形式を確認してください。")
        payload = json.dumps({"op": "set", provider + "_key": key}).encode("ascii")
        if device.rpc(8, payload).get("saved") is not True:
            raise RuntimeError("本体への保存を確認できませんでした。")
        if device.rpc(8, b'{"op":"status"}').get(configured) is not True:
            raise RuntimeError("本体への保存を確認できませんでした。")
        print(f"{name} APIキーを保存しました。本体のChat AIで{name}を選択してください。")


if __name__ == "__main__":
    try:
        parser = argparse.ArgumentParser()
        parser.add_argument("--provider", choices=("claude", "deepseek"), default="claude")
        run(parser.parse_args().provider)
    except RuntimeError as error:
        print(error, file=sys.stderr)
        sys.exit(1)
    except Exception:
        print("設定できませんでした。USB接続と本体の起動状態を確認してください。", file=sys.stderr)
        sys.exit(1)
