#!/usr/bin/env python3
"""Add a remembered Wi-Fi network over USB using local macOS dialogs.

Credentials are passed in process memory to USB, never command arguments,
files, stdout or shell history. This does not reconnect/restart the device.
"""
import argparse
import glob
import json
import subprocess
import sys
import time


def validate(ssid, password):
    if not ssid or len(ssid.encode('utf-8')) > 32 or '\0' in ssid:
        raise ValueError('SSIDはUTF-8で1〜32バイトにしてください。')
    n = len(password.encode('utf-8'))
    if '\0' in password or (n != 0 and not 8 <= n <= 64):
        raise ValueError('パスワードは8〜63バイト、または64桁の16進数です。オープンWi-Fiは空欄にします。')
    if n == 64 and (len(password) != 64 or any(c not in '0123456789abcdefABCDEF' for c in password)):
        raise ValueError('64バイトのパスワードは16進数のみ指定できます。')


def dialog(prompt, hidden=False):
    # Only fixed prompts are placed in the script; answers remain in the pipe.
    script = ('tell application "System Events"\nactivate\n'
              'set resultDialog to display dialog ' + json.dumps(prompt, ensure_ascii=False) +
              ' with title "XIAO Wi-Fi追加" default answer ""' +
              (' with hidden answer' if hidden else '') +
              ' buttons {"キャンセル", "次へ"} default button "次へ" cancel button "キャンセル"\n'
              'return text returned of resultDialog\nend tell')
    result = subprocess.run(['/usr/bin/osascript', '-e', script], capture_output=True, text=True)
    if result.returncode:
        raise InterruptedError('入力をキャンセルしました。Wi-Fi設定は変更していません。')
    return result.stdout.removesuffix('\n')


def response(port, marker, timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        line = port.readline().decode('utf-8', 'replace')
        pos = line.find(marker)
        if pos >= 0:
            return line[pos + len(marker):].strip()
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Check support without opening input dialogs')
    args = parser.parse_args()
    import serial
    ports = glob.glob('/dev/cu.usbmodem*')
    if len(ports) != 1:
        raise RuntimeError('XIAOをUSBで1台だけ接続してください。')
    with serial.Serial(ports[0], 115200, timeout=.25) as port:
        port.dtr = False
        port.rts = False
        ready = None
        for _ in range(5):
            port.write(b'\n>wifi_add_ready\n')
            port.flush()
            ready = response(port, '@wifi_add_ready ', 3)
            if ready == 'ok':
                break
        if ready != 'ok':
            raise RuntimeError('XIAOが応答しません。Wi-Fi追加対応版を書き込んでください。')
        if args.check:
            print('USBのWi-Fi追加機能は使用可能です。')
            return
        ssid = dialog('追加する2.4GHz Wi-FiのSSIDを入力してください。\n現在のWi-Fi設定も残します。')
        password = dialog('追加するWi-Fiのパスワードを入力してください。\n入力は伏せ字になり、ログやファイルに保存しません。', hidden=True)
        validate(ssid, password)
        packet = ('>wifi_add=' + json.dumps({'ssid': ssid, 'password': password}, ensure_ascii=True) + '\n').encode()
        if len(packet) >= 1024:
            raise ValueError('入力が長すぎます。')
        port.write(packet)
        port.flush()
        del packet, password, ssid
        saved = response(port, '@wifi_add ', 15)
        if saved != 'saved':
            if saved == 'error full':
                raise RuntimeError('Wi-Fiは8件保存済みです。既存設定を削除せずに処理を中止しました。')
            raise RuntimeError('保存の確認ができませんでした。入力値は表示していません。')
        print('追加Wi-FiをESP32へ保存し、保存内容を確認しました。現在の接続は維持しています。')
        print('追加Wi-Fiへの自動接続は、次回の起動・再接続時に利用できます。')


if __name__ == '__main__':
    try:
        main()
    except (InterruptedError, ValueError, RuntimeError) as exc:
        print(str(exc), file=sys.stderr)
        sys.exit(1)
    except Exception:
        print('USBまたはダイアログでエラーが発生しました。入力値は表示していません。', file=sys.stderr)
        sys.exit(1)
