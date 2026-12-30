"""Local browser setup for conversation API keys on an ESP-Mosaico."""
import argparse
import json
import re
import secrets
import webbrowser
from http.server import ThreadingHTTPServer
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.request import HTTPRedirectHandler, Request, build_opener

from mosaico_usb_setup import Device, Handler


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def test_claude(key):
    request = Request(
        "https://api.anthropic.com/v1/messages",
        data=json.dumps({
            "model": "claude-haiku-4-5",
            "max_tokens": 384,
            "system": "You are a friendly voice companion. Reply in Japanese unless asked otherwise. "
                      "Keep replies within 160 Japanese characters. Avoid Markdown. "
                      "If asked for current news, say you cannot check it here.",
            "messages": [{"role": "user", "content": "テストです。「こんにちは」とだけ答えてください。"}],
        }, ensure_ascii=False).encode("utf-8"),
        headers={"Content-Type": "application/json", "x-api-key": key,
                 "anthropic-version": "2023-06-01"},
    )
    try:
        with build_opener(NoRedirect).open(request, timeout=20) as response:
            content = json.loads(response.read(32768)).get("content", [])
        if any(block.get("type") == "text" and block.get("text") for block in content):
            return {"result": "claudeSuccess"}
        return {"result": "claudeEmpty"}
    except HTTPError as error:
        try:
            detail = json.loads(error.read(8192)).get("error", {}).get("message", "").lower()
        except (ValueError, AttributeError):
            detail = ""
        finally:
            error.close()
        if error.code == 401:
            return {"result": "claudeAuth"}
        if error.code == 400 and any(term in detail for term in ("credit balance", "spend limit", "billing")):
            return {"result": "claudeBilling"}
        if error.code == 404 or (error.code == 400 and "model" in detail):
            return {"result": "claudeModel"}
        return {"result": "claudeHttp", "status": error.code}
    except (URLError, TimeoutError, ValueError):
        return {"result": "claudeNetwork"}


def test_gemini(key):
    request = Request(
        "https://generativelanguage.googleapis.com/v1beta/models?pageSize=1",
        headers={"x-goog-api-key": key},
    )
    try:
        with build_opener(NoRedirect).open(request, timeout=15) as response:
            models = json.loads(response.read(65536)).get("models")
        return {"result": "geminiSuccess" if isinstance(models, list) else "geminiNetwork"}
    except HTTPError as error:
        with error:
            try:
                details = json.loads(error.read(8192))["error"]
                invalid = any(item.get("reason") in ("API_KEY_INVALID", "API_KEY_EXPIRED")
                              for item in details.get("details", []) if isinstance(item, dict))
            except (ValueError, KeyError, TypeError, AttributeError):
                invalid = False
        if invalid or error.code == 401:
            return {"result": "geminiInvalid"}
        return {"result": "geminiHttp", "status": error.code}
    except (URLError, TimeoutError, ValueError, AttributeError):
        return {"result": "geminiNetwork"}


class ProviderDevice(Device):
    def command(self, data):
        diagnostic = {"test_claude": test_claude, "test_gemini": test_gemini}.get(data.get("op"))
        if diagnostic is None:
            return super().command(data)
        key = data.get("key")
        if set(data) != {"op", "key"} or not isinstance(key, str) or not re.fullmatch(r"[!-~]{1,511}", key):
            raise RuntimeError("APIキーの形式を確認してください。")
        return diagnostic(key)

    def _command(self, data):
        status = super()._command({"op": "status"})
        names = {
            "openai": "OpenAI", "claude": "Claude", "deepseek": "DeepSeek",
            "glm": "GLM", "gemini": "Gemini", "qwen": "Alibaba Cloud / Qwen",
            "google": "Google Cloud Text-to-Speech", "muse": "Muse",
        }
        provider = data.get("provider")
        if not isinstance(provider, str) or provider not in names:
            raise RuntimeError("サービスを選択してください。")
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
        if provider == "muse":
            if not isinstance(key, str) or not re.fullmatch(r"mgst_[A-Za-z0-9_-]{43}", key):
                raise RuntimeError("Muse SDKトークンの形式を確認してください。")
            result = super()._command({"op": "set", "sdk_token": key})
            return {"saved": True, "restart": result.get("restart") is True}
        max_length = 255 if provider == "google" else 511
        if not isinstance(key, str) or len(key) > max_length or (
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
