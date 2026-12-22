#!/usr/bin/env python3
"""Private local USB setup UI. Optional remembered settings use macOS Keychain, never plaintext files or URLs."""
import argparse
import base64
import importlib.util
import json
import os
from pathlib import Path
import secrets
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import webbrowser

ROOT=Path(__file__).resolve().parent
if str(ROOT) not in sys.path:sys.path.insert(0,str(ROOT))
from mosaico_keychain import KeychainStore
from mosaico_remembered import SetupController
from mosaico_usb_transport import Connection
SPEC=importlib.util.spec_from_file_location('mosaico_keytool',ROOT/'mosaico_google_tts_key.py')
KEYTOOL=importlib.util.module_from_spec(SPEC);SPEC.loader.exec_module(KEYTOOL)

class Device:
    def __init__(self,tool_root=None,device_id=None):
        self.device_id=device_id;self.lock=threading.Lock();self.connection=None
    def rpc(self,method,payload):return self.connection.rpc(method,payload)
    def command(self,data):
        with self.lock:
            with Connection(self.device_id) as connection:
                KEYTOOL.check_device(connection.identity)
                self.connection=connection
                try:return self._command(dict(data))
                finally:self.connection=None
    def _command(self,data):
        op=data.get('op')
        if op not in ('status','scan','test','set','camera','gallery','gallery_close'):raise RuntimeError('操作を確認してください。')
        sdk=data.pop('sdk_token',None)
        if sdk is not None and op!='set':raise RuntimeError('トークンの保存操作を確認してください。')
        if sdk is not None and not (isinstance(sdk,str) and len(sdk)==48 and sdk.startswith('mgst_') and all(c.isascii() and(c.isalnum() or c in '_-') for c in sdk)):
            raise RuntimeError('Muse SDKトークンの形式を確認してください。')
        payload=json.dumps(data,ensure_ascii=False,separators=(',',':')).encode()
        if len(payload)>3500:raise RuntimeError('入力が長すぎます。')
        try:result=self.rpc(8,payload)
        except Exception:raise RuntimeError('USB設定に失敗しました。本体v1.9.0以降・キャラクター画面・USB接続を確認してください。') from None
        if op=='set' and result.get('saved') is not True:
            raise RuntimeError('一部の設定を保存できませんでした。状態を読み直して確認してください。')
        if sdk:
            try:ack=self.rpc(5,sdk.encode('ascii'))
            except Exception:raise RuntimeError('他の設定は送信済みですが、Muse SDKトークンの保存を確認できません。状態を読み直してください。') from None
            if ack.get('saved') is not True:raise RuntimeError('Muse SDKトークンの保存を確認できません。')
            result['restart']=True
        return result

class LazyDevice:
    """The local settings UI remains usable before USB/tools are connected."""
    def __init__(self,tool_root,device_id):self.tool_root=tool_root;self.device_id=device_id;self.device=None
    def command(self,data):
        if self.device is None:self.device=Device(self.tool_root,self.device_id)
        return self.device.command(data)

class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def reply(self,status,data,kind='application/json; charset=utf-8'):
        body=data.encode() if isinstance(data,str) else json.dumps(data,ensure_ascii=False).encode()
        self.send_response(status);self.send_header('Content-Type',kind)
        self.send_header('Cache-Control','no-store');self.send_header('X-Content-Type-Options','nosniff')
        self.send_header('Referrer-Policy','no-referrer');self.send_header('X-Frame-Options','DENY')
        self.send_header('Content-Security-Policy',"default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'")
        self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
    def valid_host(self):return self.headers.get('Host')==f'127.0.0.1:{self.server.server_port}'
    def do_GET(self):
        if not self.valid_host() or self.path!='/':return self.reply(404,{'error':'ページが見つかりません。'})
        return self.reply(200,(ROOT/'mosaico_usb_setup.html').read_text().replace('__SESSION_TOKEN__',self.server.token),'text/html; charset=utf-8')
    def do_POST(self):
        origin=f'http://127.0.0.1:{self.server.server_port}'
        if not self.valid_host() or self.path!='/api' or self.headers.get('Origin')!=origin or not secrets.compare_digest(self.headers.get('X-Setup-Token',''),self.server.token):
            return self.reply(403,{'error':'この操作は許可されていません。設定ツールを開き直してください。'})
        try:
            n=int(self.headers.get('Content-Length','0'))
            if not 0<n<=8000:raise ValueError()
            data=json.loads(self.rfile.read(n))
            if not isinstance(data,dict):raise ValueError()
        except Exception:return self.reply(400,{'error':'入力内容を確認してください。'})
        try:
            controller=getattr(self.server,"controller",None)
            result=controller.execute(data) if controller else self.server.device.command(data)
        except RuntimeError as error:return self.reply(400,{'error':str(error)})
        except Exception:return self.reply(400,{'error':'USB通信を確認してください。入力値はログに表示していません。'})
        return self.reply(200,result)

def main():
    parser=argparse.ArgumentParser(description='MosaicoをMacからUSBで設定')
    parser.add_argument('--device-id',default=KEYTOOL.DEVICE_ID)
    parser.add_argument('--no-browser',action='store_true')
    args=parser.parse_args();device=LazyDevice(ROOT,args.device_id)
    server=ThreadingHTTPServer(('127.0.0.1',0),Handler);server.device=device;server.controller=SetupController(device,KeychainStore());server.token=secrets.token_urlsafe(32)
    url=f'http://127.0.0.1:{server.server_port}/'
    print('Mosaico USBセットアップを起動しました。終了するにはこの端末でControl+Cを押してください。',flush=True)
    print(url,flush=True)
    if not args.no_browser:webbrowser.open(url)
    try:server.serve_forever()
    except KeyboardInterrupt:pass
    finally:server.server_close()
if __name__=='__main__':
    try:main()
    except Exception:print('起動できませんでした。MosaicoのUSB通信ツールを確認してください。',file=sys.stderr);raise SystemExit(1)
