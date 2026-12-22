import copy
import json
import unittest
from unittest.mock import Mock
from mosaico_remembered import SetupController

class Store:
 def __init__(self,saved=None):self.saved=copy.deepcopy(saved or {});self.writes=0
 def load(self):return copy.deepcopy(self.saved)
 def save(self,s):self.saved=copy.deepcopy(s);self.writes+=1
 def delete(self):self.saved={}

class MemoryTest(unittest.TestCase):
 def setUp(self):
  self.store=Store({'ssid':'Test-WiFi','password':'test-password','openai_key':'fake-openai-key','google_key':'fake-google-key','volume':60})
  self.device=Mock();self.device.command.return_value={'saved':True}
  self.c=SetupController(self.device,self.store)
 def test_metadata_never_exposes_secrets(self):
  r=self.c.execute({'op':'memory_status'});encoded=json.dumps(r)
  for value in ['test-password','fake-openai-key','fake-google-key']:self.assertNotIn(value,encoded)
  self.assertTrue(r['remembered']['openai_key']);self.assertEqual(r['ssid'],'Test-WiFi')
 def test_one_click_restores_full_settings(self):
  self.c.execute({'op':'send_remembered'})
  self.device.command.assert_called_once_with({'op':'set',**self.store.saved})
 def test_same_wifi_uses_remembered_password(self):
  self.c.execute({'op':'set','ssid':'Test-WiFi','password':'','use_remembered':True})
  d=self.device.command.call_args.args[0];self.assertEqual(d['password'],'test-password');self.assertEqual(d['openai_key'],'fake-openai-key')
 def test_changed_wifi_never_reuses_previous_password(self):
  self.c.execute({'op':'remember','ssid':'Other-WiFi','password':'','use_remembered':True})
  self.assertEqual(self.store.saved['password'],'');self.assertEqual(self.store.saved['ssid'],'Other-WiFi');self.device.command.assert_not_called()
 def test_new_key_replaces_only_that_key(self):
  self.c.execute({'op':'remember','openai_key':'replacement-key'})
  self.assertEqual(self.store.saved['openai_key'],'replacement-key');self.assertEqual(self.store.saved['google_key'],'fake-google-key')
 def test_remembers_before_usb_failure_and_can_retry(self):
  self.device.command.side_effect=RuntimeError('USB unavailable')
  with self.assertRaisesRegex(RuntimeError,'キーチェーンには記憶'):
   self.c.execute({'op':'set','openai_key':'new-key','remember_mac':True})
  self.assertEqual(self.store.saved['openai_key'],'new-key')
  self.device.command.side_effect=None;self.c.execute({'op':'send_remembered'})
  self.assertEqual(self.device.command.call_args.args[0]['openai_key'],'new-key')
 def test_opt_out_neither_saves_nor_reuses(self):
  self.c.execute({'op':'set','volume':45,'remember_mac':False,'use_remembered':False})
  self.device.command.assert_called_once_with({'op':'set','volume':45});self.assertEqual(self.store.writes,0)
 def test_reuse_without_saving_does_not_replace_stored_values(self):
  self.c.execute({'op':'set','volume':40,'use_remembered':True})
  self.assertEqual(self.store.saved['volume'],60);self.assertEqual(self.store.writes,0)
 def test_forget_only_changes_mac(self):
  self.c.execute({'op':'forget_remembered'});self.assertEqual(self.store.saved,{});self.device.command.assert_not_called()
 def test_invalid_settings_do_not_save_or_send(self):
  for d in [{'sdk_token':'invalid'},{'ssid':'x','password':'short'},{'volume':200},{'unknown':'x'},{'google_key':'x\nsecret'}]:
   with self.subTest(d=list(d)):
    with self.assertRaises(RuntimeError):self.c.execute({'op':'set','remember_mac':True,**d})
  self.device.command.assert_not_called();self.assertEqual(self.store.writes,0)
 def test_empty_cache_does_not_send(self):
  self.store.saved={}
  with self.assertRaises(RuntimeError):self.c.execute({'op':'send_remembered'})
  self.device.command.assert_not_called()
 def test_keychain_failure_is_visible_before_device_write(self):
  self.store.load=Mock(side_effect=RuntimeError('Keychain unavailable'))
  with self.assertRaisesRegex(RuntimeError,'Keychain'):self.c.execute({'op':'set','remember_mac':True,'volume':50})
  self.device.command.assert_not_called()
 def test_sdk_and_key_length_validation(self):
  r=self.c.execute({'op':'remember','sdk_token':'mgst_'+'a'*43,'device_token':'fake-device-token'})
  self.assertTrue(r['remembered']['sdk_token']);self.assertNotIn('fake-device-token',json.dumps(r))
if __name__=='__main__':unittest.main()
