#!/usr/bin/env python3
import argparse, json, http.client, time, threading
from pathlib import Path
parser=argparse.ArgumentParser(description="Exercise camera transfers while polling device/Muse health; never prints tokens or conversation text.")
parser.add_argument("connection", type=Path, help="private JSON from xiao_reader_setup.py")
parser.add_argument("--rounds", type=int, default=8)
args=parser.parse_args()
c=json.loads(args.connection.read_text())
headers={'X-Device-Token':c['token'],'Content-Type':'application/json'}
latencies=[]; failures=[]; stop=threading.Event()
def request(method,path,body=None,extra=None):
    conn=http.client.HTTPConnection(c['host'],c['port'],timeout=12)
    start=time.monotonic()
    try:
        conn.request(method,'/v1/'+path,body,headers| (extra or {}))
        r=conn.getresponse();data=r.read();return r.status,data,time.monotonic()-start
    finally:conn.close()
def poll():
    while not stop.is_set():
        try:
            code,data,t=request('GET','status');s=json.loads(data)
            assert code==200 and s['wifi'] and s['muse'], f'status={code} wifi/muse unavailable'
            latencies.append(t)
        except Exception as e: failures.append(type(e).__name__+': '+str(e))
        stop.wait(.5)
t=threading.Thread(target=poll);t.start()
try:
    for i in range(args.rounds):
        start=time.monotonic();code,data,_=request('POST','capture','{}');assert code==202,(code,data[:100])
        job=json.loads(data)['job']
        while time.monotonic()-start<35:
            code,data,_=request('GET','photo',extra={'X-Photo-Job':str(job)})
            if code==200:
                assert data.startswith(b'\xff\xd8') and data.endswith(b'\xff\xd9')
                assert time.monotonic()-start < 15, 'photo transfer exceeded 15 seconds'
                print(f'capture {i+1}: JPEG {len(data)} bytes, {time.monotonic()-start:.2f}s',flush=True)
                break
            assert code==202,(code,data[:100]);time.sleep(.5)
        else:raise TimeoutError('capture deadline')
        time.sleep(1)
finally:
    stop.set();t.join()
    print(f'status polls={len(latencies)}, failures={len(failures)}, max={max(latencies,default=0):.2f}s',flush=True)
    for f in failures:print(f)
    if failures:raise RuntimeError('polling failed')
