#!/usr/bin/env python3
"""Capture the last completed e-paper framebuffer over USB as a PNG.

No network credentials are required. --demo replaces the screen with the
fixed Japanese display test; omit it to capture the existing conversation.
"""
import argparse
import glob
from pathlib import Path
import struct
import time
import zlib

SIZE = 5000
MARKER = '@epaper_capture '


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


class Capture:
    def __init__(self):
        self.data = None
        self.received = None

    def feed(self, line):
        pos = line.find(MARKER)
        if pos < 0:
            return None
        fields = line[pos + len(MARKER):].split()
        if fields == ['begin', '200', '200', str(SIZE)]:
            self.data = bytearray(SIZE)
            self.received = bytearray(SIZE)
        elif fields and fields[0] == 'data' and self.data is not None:
            if len(fields) != 3:
                raise ValueError('invalid data')
            offset = int(fields[1], 16)
            block = bytes.fromhex(fields[2])
            if not block or len(block) > 64 or offset < 0 or offset + len(block) > SIZE:
                raise ValueError('invalid bounds')
            self.data[offset:offset + len(block)] = block
            self.received[offset:offset + len(block)] = b'\1' * len(block)
        elif fields and fields[0] == 'end':
            if len(fields) != 2 or self.data is None or not all(self.received):
                raise ValueError('incomplete capture')
            if checksum(self.data) != int(fields[1], 16):
                raise ValueError('capture checksum mismatch')
            return bytes(self.data)
        elif fields and fields[0] == 'error':
            raise ValueError('display not ready')
        return None


def png(data, scale=4):
    if len(data) != SIZE or not 1 <= scale <= 8:
        raise ValueError('invalid image')
    raw = bytearray()
    for y in range(200):
        row = bytearray()
        for x in range(200):
            value = 255 if data[y * 25 + x // 8] & (0x80 >> (x % 8)) else 0
            row.extend(bytes([value]) * scale)
        for _ in range(scale):
            raw.extend(b'\0' + row)
    def chunk(kind, payload):
        return struct.pack('>I', len(payload)) + kind + payload + struct.pack('>I', zlib.crc32(kind + payload) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n' +
            chunk(b'IHDR', struct.pack('>IIBBBBB', 200 * scale, 200 * scale, 8, 0, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def main():
    import serial
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, help='Output PNG path')
    parser.add_argument('--demo', action='store_true', help='Show the fixed Japanese display test first')
    parser.add_argument('--wait', type=int, default=4, choices=range(4, 121), help='Wait after opening USB, e.g. 30 seconds to speak before capture')
    parser.add_argument('--scale', type=int, default=4, choices=range(1, 9), help='Integer enlargement (default: 4)')
    args = parser.parse_args()
    ports = glob.glob('/dev/cu.usbmodem*')
    if len(ports) != 1:
        parser.error('XIAOをUSBで1台だけ接続してください。')
    # Request inactive control lines before opening. Some macOS USB drivers
    # still reset the board on open; allow boot/display time and --wait.
    port = serial.Serial(None, 115200, timeout=.25)
    port.dtr = False
    port.rts = False
    port.port = ports[0]
    try:
        port.open()
        print(f'USBを開きました。{args.wait}秒後に画面を取得します。', flush=True)
        time.sleep(args.wait)
        if args.demo:
            port.write(b'\n>epaper_test\n');port.flush()
            accepted = False
            deadline = time.monotonic() + 12
            while time.monotonic() < deadline:
                if '@epaper_test accepted' in port.readline().decode('utf-8', 'replace'):
                    accepted = True;break
            if not accepted:
                raise RuntimeError('テスト画面を表示できません。起動後に再実行してください。')
            time.sleep(4)
        data = None
        for _ in range(3):
            capture = Capture()
            port.write(b'\n>epaper_capture\n');port.flush()
            deadline = time.monotonic() + 12
            try:
                while time.monotonic() < deadline:
                    data = capture.feed(port.readline().decode('utf-8', 'replace'))
                    if data is not None:
                        break
            except ValueError:
                data = None
            if data is not None:
                break
            time.sleep(3)
        if data is None:
            raise RuntimeError('画面を取得できません。キャプチャ対応ファームウェアとUSB接続を確認してください。')
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(png(data, args.scale))
        print(f'表示画像200×200を取得しました（{args.scale}倍PNG）。保存先: {args.output}')
    finally:
        port.close()


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, OSError) as exc:
        raise SystemExit(str(exc))
