from pathlib import Path
import importlib.util,threading,unittest,json,http.client
from unittest import mock
ROOT=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('setup',ROOT/'mosaico_usb_setup.py');setup=importlib.util.module_from_spec(spec);spec.loader.exec_module(setup)
class ServerTest(unittest.TestCase):
 def setUp(self):
  self.server=setup.ThreadingHTTPServer(('127.0.0.1',0),setup.Handler);self.server.token='test-nonce';self.server.device=mock.Mock();self.server.device.command.return_value={'saved':True}
  self.thread=threading.Thread(target=self.server.serve_forever,daemon=True);self.thread.start();self.port=self.server.server_port
 def tearDown(self):self.server.shutdown();self.server.server_close();self.thread.join()
 def request(self,path='/',method='GET',body=None,headers=None):
  c=http.client.HTTPConnection('127.0.0.1',self.port);c.request(method,path,body=body,headers=headers or {});r=c.getresponse();data=r.read();h=dict(r.getheaders());c.close();return r.status,data,h
 def test_local_page_no_store_and_session_token(self):
  status,data,h=self.request();self.assertEqual(status,200);self.assertIn(b'test-nonce',data);self.assertEqual(h['Cache-Control'],'no-store');self.assertEqual(h['X-Frame-Options'],'DENY')
 def test_origin_host_nonce_checks(self):
  body=json.dumps({'op':'set','openai_key':'fake-secret'})
  for headers in [{},{'Origin':'https://evil.invalid','X-Setup-Token':'test-nonce'},{'Origin':f'http://127.0.0.1:{self.port}','X-Setup-Token':'wrong'},{'Host':'evil.invalid','Origin':f'http://127.0.0.1:{self.port}','X-Setup-Token':'test-nonce'}]:
   status,data,_=self.request('/api','POST',body,headers);self.assertEqual(status,403);self.assertNotIn(b'fake-secret',data)
  self.server.device.command.assert_not_called()
 def test_credential_post_response_does_not_echo(self):
  status,data,_=self.request('/api','POST',json.dumps({'op':'set','openai_key':'fake-secret'}),{'Origin':f'http://127.0.0.1:{self.port}','X-Setup-Token':'test-nonce'})
  self.assertEqual(status,200);self.assertEqual(json.loads(data),{'saved':True});self.assertNotIn(b'fake-secret',data)
 def test_rebinding_and_invalid_payload(self):
  self.assertEqual(self.request(headers={'Host':'evil.invalid'})[0],404)
  h={'Origin':f'http://127.0.0.1:{self.port}','X-Setup-Token':'test-nonce'}
  self.assertEqual(self.request('/api','POST','[]',h)[0],400)
  self.assertEqual(self.request('/api','POST','x'*8001,h)[0],400)
class DeviceTest(unittest.TestCase):
 def test_sdk_is_sent_last_and_blank_fields_are_not_invented(self):
  d=object.__new__(setup.Device);d.lock=threading.Lock();d.device_id='device';d.main=None;d.tools=Path('/unused');d.rpc=mock.Mock(side_effect=[{'saved':True},{'saved':True}])
  good={'device':{'board_id':'esp-mosaico','endpoint':'usb:test','firmware_mode':'normal','project_name':'muse-gadget'}}
  with mock.patch.object(setup.KEYTOOL,'invoke',return_value=good):
   r=d.command({'op':'set','volume':50,'sdk_token':'mgst_'+'a'*43})
  self.assertTrue(r['restart']);self.assertEqual(d.rpc.call_args_list[0].args[0],8);self.assertNotIn(b'mgst_',d.rpc.call_args_list[0].args[1]);self.assertEqual(d.rpc.call_args_list[1].args[0],5)
 def test_recovery_and_bad_sdk_do_not_write(self):
  d=object.__new__(setup.Device);d.lock=threading.Lock();d.device_id='device';d.main=None;d.tools=Path('/unused');d.rpc=mock.Mock()
  with mock.patch.object(setup.KEYTOOL,'invoke',return_value={'device':{'board_id':'esp-mosaico','endpoint':'usb:test','firmware_mode':'recovery','project_name':'vibe-mode'}}):
   with self.assertRaises(RuntimeError):d.command({'op':'set','sdk_token':'bad'})
  d.rpc.assert_not_called()
if __name__=='__main__':unittest.main()
