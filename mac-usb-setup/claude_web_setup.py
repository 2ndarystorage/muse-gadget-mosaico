"""Local browser setup for conversation API keys on an ESP-Mosaico."""
import argparse
import re
import secrets
import webbrowser
from http.server import ThreadingHTTPServer
from pathlib import Path

from mosaico_usb_setup import Device, Handler


class ProviderDevice(Device):
    def _command(self, data):
        status = super()._command({"op": "status"})
        names = {"claude": "Claude", "deepseek": "DeepSeek", "glm": "GLM", "gemini": "Gemini", "qwen": "Alibaba Cloud / Qwen"}
        provider = data.get("provider")
        if not isinstance(provider, str) or provider not in names:
            raise RuntimeError("会話AIを選択してください。")
        field = provider + "_configured"
        supported = isinstance(status.get(field), bool)
        settings = ("qwen_region", "qwen_workspace", "qwen_model") if provider == "qwen" else ()
        if set(data) == {"op", "provider"} and data["op"] == "status":
            return {"supported": supported, "configured": status.get(field) is True,
                    **{name: status[name] for name in settings if name in status}}
        if not supported:
            raise RuntimeError(f"先に{names[provider]}対応ファームウェアをインストールしてください。")
        if set(data) != {"op", "provider", "key", *settings} or data["op"] != "set":
            raise RuntimeError("設定項目を確認してください。")
        key = data["key"]
        if not isinstance(key, str) or len(key) > 511 or (
                not key and provider != "qwen") or any(not 0x21 <= ord(c) <= 0x7E for c in key):
            raise RuntimeError("APIキーの形式を確認してください。")
        if settings:
            region, workspace, model = (data[name] for name in settings)
            if type(region) is not int or not 0 <= region < 5:
                raise RuntimeError("Alibaba Cloudのリージョンを選択してください。")
            if not isinstance(workspace, str) or not re.fullmatch(r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?", workspace):
                raise RuntimeError("Model StudioのワークスペースIDを確認してください。")
            if not isinstance(model, str) or not re.fullmatch(r"[a-zA-Z0-9._-]{1,63}", model):
                raise RuntimeError("QwenのモデルIDを確認してください。")
            if not key and (status.get(field) is not True or region != status.get("qwen_region")
                            or workspace != status.get("qwen_workspace")):
                raise RuntimeError("選択したリージョンとワークスペースのAPIキーを入力してください。")
        changes = {name: data[name] for name in settings}
        if key:
            changes[provider + "_key"] = key
        super()._command({"op": "set", **changes})
        status = super()._command({"op": "status"})
        if status.get(field) is not True or any(status.get(name) != data[name] for name in settings):
            raise RuntimeError("本体への保存を確認できませんでした。")
        return {"saved": True}


class ProviderHandler(Handler):
    def do_GET(self):
        if not self.valid_host() or self.path != "/":
            return self.reply(404, {"error": "ページが見つかりません。"})
        page = Path(__file__).with_name("claude_key_setup.html").read_text(encoding="utf-8")
        self.reply(200, page.replace("__SESSION_TOKEN__", self.server.token), "text/html; charset=utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-browser", action="store_true")
    parser.add_argument("--port", type=int, default=0)
    args = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", args.port), ProviderHandler) as server:
        server.token = secrets.token_urlsafe(32)
        server.device = ProviderDevice()
        url = f"http://127.0.0.1:{server.server_port}/"
        print(url, flush=True)
        if not args.no_browser:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
