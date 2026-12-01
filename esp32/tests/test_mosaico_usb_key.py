"""Exercise the actual RPC parser without touching a saved device key."""
import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class USBKeyTest(unittest.TestCase):
    def test_rpc_validation_and_persistence_ack(self):
        source = (ROOT / 'components_mosaico/muse_mosaico_iris/muse_mosaico_iris.c').read_text()
        handler = source[source.index('static esp_err_t google_tts_key_set('):source.index('void muse_mirror_iris_register(void);')]
        harness = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_ARG -2
#define ESP_ERR_NO_MEM -3
typedef struct {const uint8_t *payload; size_t payload_size;} esp_iris_rpc_request_t;
static char saved[512]; static int calls, wipes; static bool save_ok=true;
static bool muse_settings_set_google_tts_key(const char *key) {
    calls++; if (!save_ok) return false; strcpy(saved,key); return true;
}
static bool muse_settings_set_openai_key(const char *key) {
    return muse_settings_set_google_tts_key(key);
}
static bool muse_link_sdk_token_set(const char *key) {return strlen(key)==48 && !strncmp(key,"mgst_",5);}
static void muse_hatch_turn_cancel(void) {}
static void muse_openai_chat_clear(void) {}
static void mbedtls_platform_zeroize(void *p,size_t n) {memset(p,0,n);wipes++;}
''' + handler + r'''
int main(void) {
    uint8_t out[100]; size_t size=99;
    esp_iris_rpc_request_t r={NULL,0};
    assert(google_tts_key_set(&r,out,sizeof(out),&size,NULL)==ESP_ERR_INVALID_ARG && size==0);
    const char *bad[]={"a b","a\nb","a\tb","\x80"};
    for(unsigned i=0;i<4;i++) {
        r.payload=(const uint8_t *)bad[i]; r.payload_size=strlen(bad[i]);
        assert(google_tts_key_set(&r,out,sizeof(out),&size,NULL)==ESP_ERR_INVALID_ARG);
    }
    r.payload=(const uint8_t *)"ab\0cd";r.payload_size=5;
    assert(google_tts_key_set(&r,out,sizeof(out),&size,NULL)==ESP_ERR_INVALID_ARG);
    r.payload=(const uint8_t *)"fake-key";r.payload_size=256;
    assert(google_tts_key_set(&r,out,sizeof(out),&size,NULL)==ESP_ERR_INVALID_ARG);
    r.payload_size=8;
    assert(google_tts_key_set(&r,out,1,&size,NULL)==ESP_ERR_NO_MEM && calls==0);
    assert(google_tts_key_set(&r,out,sizeof(out),&size,NULL)==ESP_OK);
    assert(strcmp(saved,"fake-key")==0 && size==14 && memcmp(out,"{\"saved\":true}",size)==0);
    assert(calls==1 && wipes==1);
    save_ok=false; r.payload=(const uint8_t *)"new-key!";
    assert(google_tts_key_set(&r,out,sizeof(out),&size,NULL)==ESP_FAIL && size==0);
    assert(strcmp(saved,"fake-key")==0 && wipes==2);
    save_ok=true;
    char long_key[512];memset(long_key,'x',511);long_key[511]=0;
    r.payload=(const uint8_t *)long_key;r.payload_size=511;
    /* The OpenAI path permits long project keys, Google remains capped. */
    assert(google_tts_key_set(&r,out,sizeof(out),&size,NULL)==ESP_ERR_INVALID_ARG);
    assert(google_tts_key_set(&r,out,sizeof(out),&size,(void *)1)==ESP_OK && strlen(saved)==511);
    r.payload_size=48;memcpy(long_key,"mgst_",5);
    assert(google_tts_key_set(&r,out,sizeof(out),&size,(void *)2)==ESP_OK);
    r.payload_size=49;assert(google_tts_key_set(&r,out,sizeof(out),&size,(void *)2)==ESP_ERR_INVALID_ARG);
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            c = Path(tmp)/'test.c'; exe=Path(tmp)/'test'
            c.write_text(harness)
            subprocess.run(['clang','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(c),'-o',str(exe)],check=True,capture_output=True)
            subprocess.run([str(exe)],check=True,capture_output=True,timeout=10)

    def test_mac_key_validation(self):
        spec=importlib.util.spec_from_file_location('keytool',ROOT/'tools/mosaico_google_tts_key.py')
        mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
        self.assertTrue(mod.valid_key('AIza-test_123-ABC'))
        for key in ['', 'a b','a\nb','日本語','x'*256]: self.assertFalse(mod.valid_key(key))
        self.assertTrue(mod.valid_key('x'*255))

    def test_preflight_rejects_recovery_before_key_entry(self):
        spec=importlib.util.spec_from_file_location('keytool',ROOT/'tools/mosaico_google_tts_key.py')
        mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
        normal=dict(board_id='esp-mosaico',endpoint='usb:location=2-1',
                    firmware_mode='normal',project_name='muse-gadget')
        mod.check_device(normal)
        for changes in [dict(firmware_mode='recovery',project_name='vibe-mode'),
                        dict(project_name='another-app')]:
            with self.assertRaisesRegex(RuntimeError,'Vibe Mode'):
                mod.check_device({**normal,**changes})
        with self.assertRaisesRegex(RuntimeError,'USB'):
            mod.check_device({**normal,'endpoint':'tcp:host:1234'})


if __name__=='__main__': unittest.main()
