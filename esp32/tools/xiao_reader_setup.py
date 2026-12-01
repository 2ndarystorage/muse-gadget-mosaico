#!/usr/bin/env python3
"""Read companion connection info privately and hand it to an installed app."""
import argparse, glob, json, os, pathlib, subprocess, time, urllib.parse
import serial
p=argparse.ArgumentParser();p.add_argument('--device',help='devicectl iPhone identifier');p.add_argument('--output',default=str(pathlib.Path.home()/'.xiao-muse-connection.json'));args=p.parse_args()
ports=glob.glob('/dev/cu.usbmodem*')
if len(ports)!=1:raise SystemExit('XIAOのUSBポートを1つ接続してください。')
with serial.Serial(ports[0],115200,timeout=1) as port:
 time.sleep(1.5);info=None
 for _ in range(3):
  port.write(b'\n>reader_info\n');port.flush();end=time.monotonic()+5
  while time.monotonic()<end:
   line=port.readline().decode('utf8','replace')
   if '@reader_info ' in line:
    info=json.loads(line.split('@reader_info ',1)[1]);break
  if info:break
if not info:raise SystemExit('接続情報を取得できませんでした。対応ファームウェアを確認してください。')
if info.get('host')=='0.0.0.0':raise SystemExit('XIAOのWi-Fi接続を待ってから再実行してください。')
path=pathlib.Path(args.output).expanduser();fd=os.open(path,os.O_WRONLY|os.O_CREAT|os.O_TRUNC,0o600);os.fchmod(fd,0o600)
with os.fdopen(fd,'w') as f:json.dump(info,f)
print('接続情報を非公開ファイルへ保存しました:',path)
if args.device:
 url='xiaomuse://setup?'+urllib.parse.urlencode(info)
 r=subprocess.run(['xcrun','devicectl','device','process','launch','--device',args.device,'--terminate-existing','--payload-url',url,'com.akirashow.XiaoMuse'],capture_output=True)
 if r.returncode:raise SystemExit('アプリを起動できませんでした。インストールとiPhoneのロック解除を確認してください。')
 print('iPhoneに接続情報を渡しました。「保存して接続確認」を押してください。')
