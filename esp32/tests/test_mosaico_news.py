"""Exercise real RSS parsing with malformed, duplicated and UTF-8 feed entries."""
from pathlib import Path
import subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
class NewsTest(unittest.TestCase):
 def test_rss_fields_and_bounds(self):
  source=(ROOT/'components/muse/muse_news.c').read_text()
  code=source[source.index('/* Bounded RSS'):source.index('bool muse_news_fetch')]
  main=r'''
#include <assert.h>
int main(void) {
 muse_news_result_t r;
 assert(muse_news_parse("<rss><channel><title>not a headline</title><item><title><![CDATA[日本語 &amp; 見出し]]></title><link>https://example.com/1</link><pubDate>Thu, 03 Dec 2026 12:00:00 +0900</pubDate></item><item><title>duplicate</title><link>https://example.com/1</link></item><item><title>2 &quot;two&quot;</title><link>https://example.com/2</link></item><item><title>invalid</title><link>javascript:bad</link></item><item><title>3 <b>three</b></title><link>https://example.com/3</link></item><item><title>ignored fourth</title><link>https://example.com/4</link></item></channel></rss>",&r));
 assert(r.count==3 && !strcmp(r.items[0].title,"日本語 & 見出し"));
 assert(!strcmp(r.items[1].title,"2 \"two\""));
 assert(!strcmp(r.items[2].title,"3 three"));
 assert(strstr(r.items[0].published,"2026"));
 assert(!muse_news_parse("<item><title>broken",&r) && r.error[0]);
 assert(!muse_news_parse("<title>channel only</title>",&r));
 char xml[4000];strcpy(xml,"<item><title>");
 for(int i=0;i<300;i++)strcat(xml,"日本語");
 strcat(xml,"</title><link>https://example.com</link></item>");
 assert(muse_news_parse(xml,&r));
 size_t n=strlen(r.items[0].title);assert(n<=255 && n%3==0);
 return 0;
}
'''
  with tempfile.TemporaryDirectory() as tmp:
   d=Path(tmp);(d/'t.c').write_text('#include <ctype.h>\n#include <stdio.h>\n#include <string.h>\n#include "muse_news.h"\n'+code+main)
   subprocess.run(['cc','-std=gnu11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(ROOT/'components/muse'),str(d/'t.c'),'-o',str(d/'run')],check=True,capture_output=True)
   result=subprocess.run([str(d/'run')],capture_output=True,text=True)
   self.assertEqual(result.returncode,0,result.stderr)
if __name__=='__main__':unittest.main()

class NewsWorkerTest(unittest.TestCase):
 def test_fetch_worker_partial_io_and_cancel(self):
  from test_mosaico_google_tts import FAKES,HARNESS
  import re
  harness=HARNESS[:HARNESS.index('static void read_failure')]
  harness=harness.replace('muse_google_tts.h','muse_news.h').replace('muse_google_tts_cancel','muse_news_cancel')
  start=harness.index('static const char response[]');end=harness.index('\n',start)
  harness=harness[:start]+r'static const char response[]="<rss><item><title>ニュースの見出し</title><link>https://example.com/1</link><pubDate>Thu, 03 Dec 2026</pubDate></item></rss>";'+harness[end:]
  harness=harness.replace('*(void **)dst=queued;queued=NULL;', 'memcpy(dst,queued,16);free(queued);queued=NULL;')
  harness=harness.replace('queued=*(void *const *)src;', 'queued=malloc(16);memcpy(queued,src,16);')
  harness=harness.replace('static int provider;','static int provider __attribute__((unused));')
  old='assert(!strcmp(cfg->url,provider==1 ? "https://api.openai.com/v1/audio/speech" : "https://texttospeech.googleapis.com/v1/text:synthesize"));'
  harness=harness.replace(old,'assert(!strcmp(cfg->url,MUSE_NEWS_FEED));')
  harness+='''
int muse_settings_news_count(void){return 3;}
int muse_settings_news_region(void){return 0;}
bool muse_news_weather_parse(const char *j,muse_news_result_t *r){(void)j;(void)r;return false;}

int main(void) {
 muse_news_init();assert(muse_news_start());run_worker();
 char text[1024];bool failed=false;
 assert(muse_news_read(text,sizeof(text),&failed) && !failed && strstr(text,"ニュースの見出し"));
 assert(!muse_news_read(text,sizeof(text),&failed));
 status=503;assert(muse_news_start());run_worker();
 assert(muse_news_read(text,sizeof(text),&failed) && failed);
 status=200;assert(muse_news_start());cancel_read=true;run_worker();
 assert(!muse_news_read(text,sizeof(text),&failed));
 assert(muse_news_start());run_worker();
 assert(muse_news_read(text,sizeof(text),&failed) && !failed);
 length_override=999999;assert(muse_news_start());run_worker();
 assert(muse_news_read(text,sizeof(text),&failed) && failed);
 return 0;
}
'''
  with tempfile.TemporaryDirectory() as tmp:
   d=Path(tmp);(d/'fakes.h').write_text(FAKES)
   for name in ['esp_crt_bundle.h','esp_heap_caps.h','esp_http_client.h','freertos/FreeRTOS.h','freertos/queue.h','freertos/semphr.h','freertos/task.h']:
    p=d/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('#include "fakes.h"\n')
   (d/'esp_err.h').write_text('typedef int esp_err_t;\n')
   (d/'sdkconfig.h').write_text('#define CONFIG_MUSE_BOARD_ESP_MOSAICO 1\n')
   (d/'h.c').write_text(harness)
   built=subprocess.run(['cc','-std=gnu11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(d),'-I'+str(ROOT/'components/muse'),str(d/'h.c'),str(ROOT/'components/muse/muse_news.c'),'-o',str(d/'run')],text=True,capture_output=True)
   self.assertEqual(built.returncode,0,built.stderr)
   tested=subprocess.run([str(d/'run')],capture_output=True,text=True,timeout=10)
   self.assertEqual(tested.returncode,0,tested.stderr)
