"""Merge remembered settings on the Mac. Only metadata goes to the browser."""
import re
import threading

SECRETS=('password','sdk_token','openai_key','google_key','device_token')
PREFS=('chat_provider','tts_provider','model','speaker','wake_word','volume','brightness','sleep','muse_server','vm_id')
ALLOWED=set(SECRETS+PREFS+('ssid',))

def validate(values):
    if set(values)-ALLOWED:raise RuntimeError('設定項目を確認してください。')
    for name,value in values.items():
        if name in ('speaker','wake_word'):
            if not isinstance(value,bool):raise RuntimeError('設定値を確認してください。')
        elif name in ('chat_provider','tts_provider','volume','brightness','sleep'):
            lo,hi={'chat_provider':(0,1),'tts_provider':(0,2),'volume':(0,100),'brightness':(10,100),'sleep':(0,86400)}[name]
            if type(value) is not int or not lo<=value<=hi:raise RuntimeError('設定値の範囲を確認してください。')
        else:
            limit={'ssid':32,'password':64,'sdk_token':48,'openai_key':511,'google_key':255,'device_token':1023,'model':63,'muse_server':63,'vm_id':63}[name]
            if not isinstance(value,str) or len(value.encode())>limit or any(ord(c)<32 or ord(c)==127 for c in value):raise RuntimeError('入力の長さ・文字を確認してください。')
            if name in SECRETS[1:] and value and not all(0x21<=ord(c)<=0x7e for c in value):raise RuntimeError('キーの形式を確認してください。')
            if name=='sdk_token' and value and not re.fullmatch(r'mgst_[A-Za-z0-9_-]{43}',value):raise RuntimeError('Muse SDKトークンの形式を確認してください。')
    if 'ssid' in values:
        if not values['ssid']:raise RuntimeError('Wi-FiのSSIDを入力してください。')
        password=values.get('password','')
        if password and not (8<=len(password.encode())<=63 or re.fullmatch('[0-9A-Fa-f]{64}',password)):
            raise RuntimeError('Wi-Fiパスワードは8〜63バイト、または64桁の16進数で入力してください。')

def metadata(saved):
    return {'available':bool(saved),'ssid':saved.get('ssid',''),
            'remembered':{k:bool(saved.get(k)) for k in SECRETS},
            'settings':{k:saved[k] for k in PREFS if k in saved}}

class SetupController:
    def __init__(self,device,store):self.device=device;self.store=store;self.lock=threading.Lock()
    def load(self):
        saved=self.store.load();validate(saved);return saved
    def execute(self,data):
        with self.lock:
            data=dict(data);op=data.pop('op',None)
            if op=='memory_status':return metadata(self.load())
            if op=='forget_remembered':
                self.store.delete();return metadata({})
            if op not in ('set','remember','send_remembered'):
                return self.device.command({'op':op,**data})
            remember=data.pop('remember_mac',False)
            reuse=data.pop('use_remembered',False)
            if type(remember) is not bool or type(reuse) is not bool:raise RuntimeError('記憶の設定を確認してください。')
            saved=self.load() if remember or reuse or op in ('remember','send_remembered') else {}
            if op=='send_remembered':
                if not saved:raise RuntimeError('Macに記憶した設定がありません。最初に入力して記憶してください。')
                if data:raise RuntimeError('保存設定の送信操作を確認してください。')
                return self.device.command({'op':'set',**saved})
            # Empty key fields preserve remembered credentials. A new SSID never
            # silently receives the previous network's password.
            incoming={k:v for k,v in data.items() if k not in SECRETS[1:] or v!=''}
            merged=dict(incoming)
            if reuse:
                for key in SECRETS[1:]:
                    if key not in merged and saved.get(key):merged[key]=saved[key]
                if 'ssid' in merged and merged['ssid']==saved.get('ssid') and not merged.get('password'):
                    merged['password']=saved.get('password','')
            validate(merged)
            retained=False
            if remember or op=='remember':
                updated={**saved,**merged}
                # A changed network with an empty password means open Wi-Fi.
                if 'ssid' in merged and merged['ssid']!=saved.get('ssid'):updated['password']=merged.get('password','')
                validate(updated);self.store.save(updated);retained=True
            if op=='remember':return {'mac_saved':True,**metadata(updated)}
            try:result=self.device.command({'op':'set',**merged})
            except Exception as error:
                if retained:raise RuntimeError('Macのキーチェーンには記憶しました。本体への送信は確認できません。USB接続を確認し「記憶した設定を本体へ送る」を押してください。') from None
                raise error
            return {**result,'mac_saved':retained}
