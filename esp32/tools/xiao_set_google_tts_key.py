#!/usr/bin/env python3
"""Configure or check Google TTS over USB without displaying the key."""
import getpass
import glob
import sys
import time
import serial

ports = glob.glob('/dev/cu.usbmodem*')
if len(ports) != 1:
    sys.exit('XIAOのUSBポートを1つ接続してください: ' + ', '.join(ports))

def response(port, marker, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        line = port.readline().decode('utf-8', 'replace')
        pos = line.find(marker)
        if pos >= 0:
            return line[pos + len(marker):].strip()
    return None

with serial.Serial(ports[0], 115200, timeout=1) as port:
    time.sleep(1.5)
    status = None
    for _ in range(3):
        port.write(b'\n>google_tts_status\n')
        port.flush()
        status = response(port, '@google_tts_status ', 4)
        if status is not None:
            break
    if status is None:
        sys.exit('XIAOの準備完了を確認できません。USBを接続し直してください。')
    if status == 'configured' and '--replace' not in sys.argv:
        print('Google Cloud TTSのAPIキーは設定済みです。')
        sys.exit(0)
    if '--status' in sys.argv:
        sys.exit('APIキーはまだ設定されていません。')
    key = getpass.getpass('Google Cloud TTS APIキー（画面には表示されません）: ').strip()
    if not 20 <= len(key) <= 200 or any(c.isspace() for c in key):
        sys.exit('APIキーの形式を確認してください。')
    port.write(('\n>google_tts_key=' + key + '\n').encode())
    port.flush()
    key = None
    saved = response(port, '@google_tts_key ', 15)
    if saved == 'ok':
        print('設定を保存しました。XIAOが再起動します。')
    elif saved:
        sys.exit('保存に失敗しました: ' + saved)
    else:
        time.sleep(2)
        port.write(b'\n>google_tts_status\n')
        port.flush()
        status = response(port, '@google_tts_status ', 10)
        if status == 'configured':
            print('再起動後の確認で、APIキーの保存を確認しました。')
        else:
            sys.exit('保存を確認できませんでした。USB接続を確認してください。')
