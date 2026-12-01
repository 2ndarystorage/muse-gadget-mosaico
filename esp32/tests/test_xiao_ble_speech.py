"""BLE text framing: complete delivery before playback, bounds and UTF-8."""
from pathlib import Path
import subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
class BLETextPacket(unittest.TestCase):
 def test_fragment_order_commit_utf8_cancel_and_boundaries(self):
  with tempfile.TemporaryDirectory() as tmp:
   d=Path(tmp);c=d/'packet.c';exe=d/'packet'
   c.write_text(r'''#include <assert.h>
#include "xiao_ble_packet.h"
int main(void) {
 xiao_ble_packet_t p={0};uint8_t data[100];memset(data,'a',64);
 const char *text="こんにちは🙂";size_t n=64+strlen(text);memcpy(data+64,text,strlen(text));
 uint8_t begin[]={1,n&255,n>>8,4,3,2,1},commit=3;
 assert(xiao_ble_packet_feed(&p,begin,7)==0 && p.job==0x01020304);
 for(size_t i=0;i<n;) {
  uint8_t chunk[20]={2,i&255,i>>8};size_t size=n-i;if(size>17)size=17;
  memcpy(chunk+3,data+i,size);assert(xiao_ble_packet_feed(&p,chunk,size+3)==0);i+=size;
 }
 assert(xiao_ble_packet_feed(&p,&commit,1)==1);
 assert(!strcmp((char *)p.bytes+64,text));
 assert(xiao_ble_packet_feed(&p,begin,7)==0);
 assert(xiao_ble_packet_feed(&p,&commit,1)==-1 && !p.expected);
 assert(xiao_ble_packet_feed(&p,begin,7)==0);
 uint8_t gap[]={2,1,0,42};assert(xiao_ble_packet_feed(&p,gap,4)==-1);
 assert(xiao_ble_packet_feed(&p,begin,7)==0);
 uint8_t chunk[]={2,0,0,42};assert(xiao_ble_packet_feed(&p,chunk,4)==0);
 assert(xiao_ble_packet_feed(&p,chunk,4)==-1);
 uint8_t cancel=4;assert(xiao_ble_packet_feed(&p,begin,7)==0);
 assert(xiao_ble_packet_feed(&p,&cancel,1)==0 && !p.expected);
 uint8_t huge[]={1,255,255,1,0,0,0};assert(xiao_ble_packet_feed(&p,huge,7)==-1);
 assert(!xiao_ble_utf8((uint8_t *)"\xc0\x80",2));
 assert(!xiao_ble_utf8((uint8_t *)"\xed\xa0\x80",3));
 assert(!xiao_ble_utf8((uint8_t *)"\xf4\x90\x80\x80",4));
 assert(!xiao_ble_utf8((uint8_t *)"a\0b",3));
 assert(xiao_ble_utf8((uint8_t *)"日本語🙂",strlen("日本語🙂")));
 return 0;
}''')
   subprocess.run(['cc','-std=c11','-fsanitize=address,undefined','-I',str(ROOT/'main'),str(c),'-o',str(exe)],check=True,capture_output=True)
   subprocess.run([str(exe)],check=True,capture_output=True)
