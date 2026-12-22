"""macOS login Keychain storage. Secret values never enter subprocess arguments."""
import ctypes as C
import json
import sys

class KeychainStore:
    def __init__(self,service='jp.mosaico.usb-setup',account='remembered-settings-v1'):
        self.service=service;self.account=account
    def _frameworks(self):
        if sys.platform!='darwin':raise RuntimeError('Macへの記憶にはmacOSのキーチェーンが必要です。')
        cf=C.CDLL('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')
        sec=C.CDLL('/System/Library/Frameworks/Security.framework/Security')
        cf.CFStringCreateWithCString.argtypes=[C.c_void_p,C.c_char_p,C.c_uint32];cf.CFStringCreateWithCString.restype=C.c_void_p
        cf.CFDataCreate.argtypes=[C.c_void_p,C.c_void_p,C.c_long];cf.CFDataCreate.restype=C.c_void_p
        cf.CFDictionaryCreate.argtypes=[C.c_void_p,C.POINTER(C.c_void_p),C.POINTER(C.c_void_p),C.c_long,C.c_void_p,C.c_void_p];cf.CFDictionaryCreate.restype=C.c_void_p
        cf.CFRelease.argtypes=[C.c_void_p];cf.CFRelease.restype=None
        cf.CFGetTypeID.argtypes=[C.c_void_p];cf.CFGetTypeID.restype=C.c_ulong
        cf.CFDataGetTypeID.argtypes=[];cf.CFDataGetTypeID.restype=C.c_ulong
        cf.CFDataGetLength.argtypes=[C.c_void_p];cf.CFDataGetLength.restype=C.c_long
        cf.CFDataGetBytePtr.argtypes=[C.c_void_p];cf.CFDataGetBytePtr.restype=C.c_void_p
        sec.SecItemCopyMatching.argtypes=[C.c_void_p,C.POINTER(C.c_void_p)];sec.SecItemCopyMatching.restype=C.c_int32
        sec.SecItemAdd.argtypes=[C.c_void_p,C.c_void_p];sec.SecItemAdd.restype=C.c_int32
        sec.SecItemUpdate.argtypes=[C.c_void_p,C.c_void_p];sec.SecItemUpdate.restype=C.c_int32
        sec.SecItemDelete.argtypes=[C.c_void_p];sec.SecItemDelete.restype=C.c_int32
        return cf,sec
    def _run(self,op,settings=None):
        cf,sec=self._frameworks();owned=[]
        def constant(lib,name):return C.c_void_p.in_dll(lib,name).value
        def string(value):
            p=cf.CFStringCreateWithCString(None,value.encode('utf-8'),0x08000100)
            if not p:raise RuntimeError('キーチェーン用の設定を準備できませんでした。')
            owned.append(p);return p
        def dictionary(entries):
            keys=(C.c_void_p*len(entries))(*(constant(sec,k) for k in entries))
            values=(C.c_void_p*len(entries))(*entries.values())
            p=cf.CFDictionaryCreate(None,keys,values,len(entries),None,None)
            if not p:raise RuntimeError('キーチェーン用の設定を準備できませんでした。')
            owned.append(p);return p
        try:
            base={'kSecClass':constant(sec,'kSecClassGenericPassword'),'kSecAttrService':string(self.service),'kSecAttrAccount':string(self.account)}
            if op=='load':
                q=dictionary({**base,'kSecReturnData':constant(cf,'kCFBooleanTrue'),'kSecMatchLimit':constant(sec,'kSecMatchLimitOne')})
                result=C.c_void_p();status=sec.SecItemCopyMatching(q,C.byref(result))
                if status==-25300:return {}
                self._check(status)
                if not result.value:raise RuntimeError('キーチェーンの保存設定を読み出せませんでした。')
                owned.append(result.value)
                if cf.CFGetTypeID(result)!=cf.CFDataGetTypeID():raise RuntimeError('キーチェーンの保存形式を確認してください。')
                n=cf.CFDataGetLength(result)
                if not 0<n<=16384:raise RuntimeError('キーチェーンの保存形式を確認してください。')
                try:data=json.loads(C.string_at(cf.CFDataGetBytePtr(result),n))
                except (ValueError,UnicodeError):raise RuntimeError('キーチェーンの保存形式を確認してください。') from None
                if not isinstance(data,dict):raise RuntimeError('キーチェーンの保存形式を確認してください。')
                return data
            query=dictionary(base)
            if op=='delete':
                status=sec.SecItemDelete(query)
                if status!=-25300:self._check(status)
                return
            raw=json.dumps(settings,ensure_ascii=False,separators=(',',':')).encode()
            if len(raw)>16384:raise RuntimeError('記憶する設定が長すぎます。')
            buffer=C.create_string_buffer(raw);value=cf.CFDataCreate(None,C.cast(buffer,C.c_void_p),len(raw));owned.append(value)
            update=dictionary({'kSecValueData':value})
            status=sec.SecItemUpdate(query,update)
            if status==-25300:
                status=sec.SecItemAdd(dictionary({**base,'kSecValueData':value,'kSecAttrLabel':string('Mosaico USBセットアップ 保存設定')}),None)
            self._check(status)
        finally:
            for p in reversed(owned):
                if p:cf.CFRelease(p)
    @staticmethod
    def _check(status):
        if status:
            raise RuntimeError(f'キーチェーンにアクセスできませんでした（コード {status}）。macOSの確認画面で許可するか、「Macに記憶する」「記憶したキーを再利用」をオフにしてください。')
    def load(self):return self._run('load')
    def save(self,settings):self._run('save',settings)
    def delete(self):self._run('delete')
