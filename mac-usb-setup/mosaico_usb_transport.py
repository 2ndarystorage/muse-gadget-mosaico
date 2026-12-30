"""USB setup over the SDK's ESP-Iris serial transport; no Gateway required."""
from pathlib import Path
import json
import struct
import sys
import threading
import zlib
sys.path.insert(0,str(Path(__file__).resolve().parent/'vendor'))
import iris_serial as iris


def decode_identity(payload, port, expected_id=None):
    fields={};at=0
    while at<len(payload):
        if at+3>len(payload):raise ValueError('Incomplete identity')
        tag,n=struct.unpack_from('<BH',payload,at);at+=3
        if at+n>len(payload) or tag in fields:raise ValueError('Invalid identity')
        fields[tag]=payload[at:at+n];at+=n
    text=lambda tag:fields.get(tag,b'').decode('utf-8')
    device_id=fields.get(1,b'').hex()
    if expected_id and device_id!=expected_id:raise ValueError('Device identity differs')
    return {'board_id':text(0x11),'project_name':text(9),'app_version':text(10),
            'firmware_mode':{b'\1':'normal',b'\2':'recovery'}.get(fields.get(0x0e),'unknown'),
            'device_id':device_id,'endpoint':'usb:'+port}


class SetupLink(iris.IrisClient):
    def close(self):
        # The serial read has a short timeout. Let it finish before pySerial
        # closes its Windows overlapped-I/O handles.
        link, self.link = self.link, None
        if self.reader is not None and self.reader.ident is not None:
            self.reader.join()
        if link is not None:
            link.close()

    def dispatch(self, raw):
        # Identity belongs to HELLO; STATUS only carries current counters.
        try:
            plain=iris.cobs_decode(raw)
            header=iris.ENVELOPE.unpack_from(plain)
            if (header[0]==b'IRIS' and header[3:5]==(iris.CONTROL,iris.HELLO)
                    and len(plain)==iris.ENVELOPE.size+header[-1]+4
                    and zlib.crc32(plain[:-4])==struct.unpack_from('<I',plain,len(plain)-4)[0]):
                self.hello=plain[iris.ENVELOPE.size:-4]
        except (ValueError,struct.error):pass
        super().dispatch(raw)
    def connect_setup(self):
        self.link=self.open_port(self.port)
        self.reader=threading.Thread(target=self.read,daemon=True);self.reader.start()
        if not self.ready.wait(5):raise ConnectionError('ESP-Iris did not answer')
        if not getattr(self,'hello',None):raise ValueError('Missing HELLO identity')
        return self.hello
    def setup_rpc(self,method,payload):
        service=0x4d41
        _,type_,_,body=self.request(iris.CONTROL,iris.REQUEST,
            struct.pack('<HHIHH',service,method,5000,len(payload),0)+payload,timeout=8)
        if type_!=iris.RESPONSE or len(body)<12:raise ValueError('Invalid RPC response')
        got,returned,result,n,_=struct.unpack_from('<HHiHH',body)
        if (got,returned)!=(service,method) or len(body)!=12+n:raise ValueError('Invalid RPC envelope')
        if result:raise ConnectionError('Device refused setup RPC')
        result=json.loads(body[12:])
        if not isinstance(result,dict):raise ValueError('Invalid setup response')
        return result


class Connection:
    def __init__(self,device_id=None):self.device_id=device_id;self.client=None
    def __enter__(self):
        try:
            if iris.gateway_running():
                raise RuntimeError('Mosaicoの開発ツールやGatewayがUSBを使用中です。終了してから再試行してください。')
            found=iris.usb_boards()
            if self.device_id:found=[x for x in found if x[0]==self.device_id]
            if not found:raise RuntimeError('USB接続したMosaicoが見つかりません。データ対応ケーブルで接続し、キャラクター画面で起動してください。')
            if len(found)!=1:raise RuntimeError('複数のMosaicoを検出しました。設定する1台だけをUSB接続してください。')
            device_id,port=found[0];self.client=SetupLink(port)
            self.identity=decode_identity(self.client.connect_setup(),port,device_id)
            return self
        except RuntimeError:
            self.__exit__(None,None,None);raise
        except Exception:
            self.__exit__(None,None,None)
            raise RuntimeError('USBに接続できませんでした。ほかのMosaicoツールを終了し、USBを接続し直してください。') from None
    def rpc(self,method,payload):return self.client.setup_rpc(method,payload)
    def __exit__(self,*args):
        if self.client:self.client.close();self.client=None
