import json,struct,threading,unittest,zlib
from unittest import mock
import mosaico_usb_transport as transport
import mosaico_usb_setup as setup
iris=transport.iris
ID=iris.DEVICE_PREFIX+'000000000001'
def tlv(tag,value):return struct.pack('<BH',tag,len(value))+value
def identity(role=1):
 return b''.join([tlv(1,bytes.fromhex(ID)),tlv(9,b'muse-gadget'),tlv(10,b'2.2.2'),tlv(14,bytes([role])),tlv(17,b'esp-mosaico'),tlv(23,b'\1')])
def frame(type_,payload,rid=0):
 p=iris.ENVELOPE.pack(b'IRIS',2,32,0,type_,0,0,42,rid,0,1,len(payload))+payload
 return iris.cobs_encode(p+struct.pack('<I',zlib.crc32(p)))+b'\0'
class FakePort:
 def __init__(self):self.data=bytearray(frame(iris.HELLO,identity()));self.cv=threading.Condition();self.closed=False;self.requests=[]
 @property
 def in_waiting(self):return len(self.data)
 def read(self,n):
  with self.cv:
   if not self.data and not self.closed:self.cv.wait(.05)
   b=bytes(self.data[:n]);del self.data[:n];return b
 def write(self,data):
  p=iris.cobs_decode(data[:-1]);h=iris.ENVELOPE.unpack_from(p);body=p[32:-4]
  if h[4]==iris.HELLO_ACK:answer=frame(iris.AUTH_RESULT,b'\1')
  elif h[4]==iris.REQUEST:
   service,method,_,size,_=struct.unpack_from('<HHIHH',body);request=json.loads(body[12:]) if method==8 else None
   self.requests.append((service,method,request))
   assert service==0x4d41 and size==len(body)-12
   result=json.dumps({'setup_version':1,'wifi_state':3} if request and request['op']=='status' else {'saved':True}).encode()
   answer=frame(iris.RESPONSE,struct.pack('<HHiHH',service,method,0,len(result),0)+result,h[8])
  else:raise AssertionError('Unexpected request')
  with self.cv:self.data.extend(answer);self.cv.notify_all()
  return len(data)
 def close(self):
  with self.cv:self.closed=True;self.cv.notify_all()
class TransportTest(unittest.TestCase):
 def test_real_wire_handshake_status_and_cleanup(self):
  port=FakePort()
  with mock.patch.object(iris,'gateway_running',return_value=False),mock.patch.object(iris,'usb_boards',return_value=[(ID,'fake-usb')]),mock.patch.object(iris,'open_data_port',return_value=port):
   result=setup.Device().command({'op':'status'})
  self.assertEqual(result,{'setup_version':1,'wifi_state':3});self.assertTrue(port.closed)
  self.assertEqual(port.requests,[(0x4d41,8,{'op':'status'})])
 def test_identity_and_truncation(self):
  self.assertEqual(transport.decode_identity(identity(),'test',ID)['firmware_mode'],'normal')
  for body in [b'\1',b'\1\x20\0x',identity()+tlv(1,b'bad')]:
   with self.assertRaises(ValueError):transport.decode_identity(body,'test')
  with self.assertRaises(ValueError):transport.decode_identity(identity(),'test','other')
 def test_missing_multiple_and_busy_do_not_open(self):
  for busy,boards in [(False,[]),(False,[(ID,'a'),(ID,'b')]),(True,[(ID,'a')])]:
   with self.subTest(busy=busy,boards=len(boards)),mock.patch.object(iris,'gateway_running',return_value=busy),mock.patch.object(iris,'usb_boards',return_value=boards),mock.patch.object(transport,'SetupLink') as client:
    with self.assertRaises(RuntimeError):
     with transport.Connection():pass
    client.assert_not_called()
 def test_recovery_does_not_send_credentials(self):
  c=mock.MagicMock();c.__enter__.return_value=c;c.identity=transport.decode_identity(identity(2),'test')
  with mock.patch.object(setup,'Connection',return_value=c):
   with self.assertRaises(RuntimeError):setup.Device().command({'op':'set','openai_key':'fake-secret'})
  c.rpc.assert_not_called()
 def test_bad_rpc_envelope_rejected(self):
  link=transport.SetupLink('test');body=struct.pack('<HHiHH',0x4d41,999,0,2,0)+b'{}'
  with mock.patch.object(link,'request',return_value=(0,iris.RESPONSE,0,body)):
   with self.assertRaises(ValueError):link.setup_rpc(8,b'{}')
 def test_usb_disconnect_closes_client(self):
  with mock.patch.object(iris,'gateway_running',return_value=False),mock.patch.object(iris,'usb_boards',return_value=[(ID,'a')]),mock.patch.object(transport,'SetupLink') as cls:
   cls.return_value.connect_setup.side_effect=OSError('fake disconnect')
   with self.assertRaises(RuntimeError):
    with transport.Connection():pass
   cls.return_value.close.assert_called_once()
if __name__=='__main__':unittest.main()
