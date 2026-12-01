"""USB Wi-Fi addition: validation, preservation and credential-safe replies."""
import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]

class WifiDialog(unittest.TestCase):
    def test_input_validation(self):
        spec=importlib.util.spec_from_file_location('wifi_setup',ROOT/'tools/xiao_add_wifi.py')
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        for ssid,password in [('network','12345678'),('network',''),('あ'*10,'f'*64)]:
            module.validate(ssid,password)
        for ssid,password in [('', '12345678'),('あ'*11,'12345678'),('network','short'),('network','g'*64),('network','x'*65),('net\0work','12345678')]:
            with self.subTest(ssid=ssid,password_length=len(password)),self.assertRaises(ValueError):
                module.validate(ssid,password)

class WifiUsb(unittest.TestCase):
    def test_add_update_capacity_and_no_credential_output(self):
        source=(ROOT/'main/sdk_token_console.c').read_text()
        handler=source.split('static bool wifi_add_command(',1)[1].split('\n#endif',1)[0]
        cjson=ROOT/'managed_components/espressif__cjson/cJSON'
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp);c=d/'wifi.c';binary=d/'wifi'
            c.write_text(r'''#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#define WIFI_KNOWN_MAX 8
typedef struct {char ssid[33],password[65];} net_t;
typedef struct {int count;net_t nets[8];} wifi_known_list_t;
static wifi_known_list_t saved;
static int writes,wipes;
int wifi_known_load(wifi_known_list_t *p) {*p=saved;return p->count;}
void wifi_known_wipe(wifi_known_list_t *p) {memset(p,0,sizeof(*p));wipes++;}
bool wifi_known_remember(const char *ssid,const char *pass,int hidden) {
 assert(hidden==-1);writes++;
 int at=saved.count;for(int i=0;i<saved.count;i++)if(!strcmp(saved.nets[i].ssid,ssid))at=i;
 if(at==saved.count)saved.count++;
 strcpy(saved.nets[at].ssid,ssid);strcpy(saved.nets[at].password,pass);return true;
}
void network_proxy_delete_json(cJSON *p) {cJSON_Delete(p);}
static bool wifi_add_command('''+handler+r'''
int main(void) {
 saved.count=1;strcpy(saved.nets[0].ssid,"existing_fixture");strcpy(saved.nets[0].password,"existing_secret_fixture");
 assert(wifi_add_command("wifi_add_ready"));
 assert(wifi_add_command("wifi_add={\"ssid\":\"new_fixture\",\"password\":\"new_secret_fixture\"}"));
 assert(writes==1 && saved.count==2 && !strcmp(saved.nets[0].password,"existing_secret_fixture"));
 assert(!strcmp(saved.nets[1].password,"new_secret_fixture"));
 assert(wifi_add_command("wifi_add={\"ssid\":\"new_fixture\",\"password\":\"updated_secret_fixture\"}"));
 assert(writes==2 && saved.count==2);
 assert(wifi_add_command("wifi_add={\"ssid\":\"\",\"password\":\"12345678\"}"));assert(writes==2);
 assert(wifi_add_command("wifi_add={\"ssid\":\"bad\",\"password\":\"short\"}"));assert(writes==2);
 assert(wifi_add_command("wifi_add={bad json"));assert(writes==2);
 saved.count=8;
 assert(wifi_add_command("wifi_add={\"ssid\":\"ninth\",\"password\":\"12345678\"}"));assert(writes==2);
 assert(!wifi_add_command("other"));assert(wipes>0);
 return 0;
}
''')
            subprocess.run(['cc','-std=c11','-I',str(cjson),str(c),str(cjson/'cJSON.c'),'-lm','-o',str(binary)],check=True,capture_output=True)
            result=subprocess.run([str(binary)],check=True,capture_output=True,text=True)
            self.assertNotIn('fixture',result.stdout)
            self.assertNotIn('12345678',result.stdout)
            self.assertIn('@wifi_add saved',result.stdout)
            self.assertIn('@wifi_add error full',result.stdout)
