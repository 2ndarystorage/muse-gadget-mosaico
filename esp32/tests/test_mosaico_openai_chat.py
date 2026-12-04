"""Run the real asynchronous chat worker with bounded fake HTTP responses."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from test_mosaico_google_tts import FAKES, HARNESS

ROOT=Path(__file__).resolve().parents[1]

class OpenAIChatTest(unittest.TestCase):
    def test_reply_history_errors_partial_io_and_cancel(self):
        harness=HARNESS[:HARNESS.index('static void read_failure')]
        harness=harness.replace('muse_google_tts.h','muse_openai_chat.h').replace('muse_google_tts_cancel','muse_openai_chat_cancel')
        start=harness.index('static const char response[]')
        end=harness.index('\n',start)
        harness=harness[:start]+'static const char *response;'+harness[end:]
        harness=harness.replace('sizeof(response)-1','strlen(response)')
        harness=harness.replace('static const char *response;', 'static const char *response, *next_response;')
        harness=harness.replace('static char request_body[2048];','static char request_body[16384];')
        harness=harness.replace('int esp_http_client_cleanup(void *p) {(void)p;return 0;}', 'int esp_http_client_cleanup(void *p) {(void)p;if(next_response){response=next_response;next_response=NULL;}return 0;}')
        old='assert(!strcmp(cfg->url,provider==1 ? "https://api.openai.com/v1/audio/speech" : "https://texttospeech.googleapis.com/v1/text:synthesize"));'
        harness=harness.replace(old,'assert(!strcmp(cfg->url,"https://api.openai.com/v1/responses"));')
        harness=harness.replace('static int provider;','static int provider __attribute__((unused));')
        harness+='''
static int captures;static bool camera_missing,cancel_camera;
bool mosaico_camera_capture(char **jpeg,const char **error) {captures++;if(camera_missing){*jpeg=NULL;*error="no camera";return false;}*jpeg=strdup("/9j/2Q==");*error=NULL;if(cancel_camera){cancel_camera=false;muse_openai_chat_cancel();}return true;}
#include "muse_news.h"
static int news_fetches;
bool muse_news_fetch(muse_news_result_t *r) {memset(r,0,sizeof(*r));r->count=1;strcpy(r->items[0].title,"Live headline");strcpy(r->items[0].link,"https://example.com/news");news_fetches++;return true;}

void muse_settings_openai_model(char *out,size_t n) {snprintf(out,n,"gpt-4.1-mini");}
int main(void) {
 const char *valid="{\\"output\\":[{\\"type\\":\\"message\\",\\"content\\":[{\\"type\\":\\"output_text\\",\\"text\\":\\"こんにちは\\"}]}]}";
 response=valid;
 muse_openai_chat_init();
 configured=false;assert(!muse_openai_chat_start("hello"));configured=true;
 assert(muse_openai_chat_start("hello"));run_worker();
 char text[1024];bool failed=false;
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed && !strcmp(text,"こんにちは"));
 assert(!muse_openai_chat_reply(text,sizeof(text),&failed));
 assert(strstr(request_body,"gpt-4.1-mini") && strstr(request_body,"\\"store\\":false"));
 assert(muse_openai_chat_start("second"));run_worker();
 assert(strstr(request_body,"hello") && strstr(request_body,"こんにちは") && strstr(request_body,"second"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 status=401;assert(muse_openai_chat_start("denied"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed);
 char state[64];muse_openai_chat_status(state,sizeof(state));assert(strstr(state,"401"));
 status=200;assert(muse_openai_chat_start("cancelled"));cancel_read=true;run_worker();
 assert(!muse_openai_chat_reply(text,sizeof(text),&failed));
 assert(muse_openai_chat_start("after cancel"));run_worker();
 assert(!strstr(request_body,"cancelled") && !strstr(request_body,"denied"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 response="{\\"output\\":[]}";
 assert(muse_openai_chat_start("empty"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed);
 response=valid;
 muse_openai_chat_clear();assert(muse_openai_chat_start("new chat"));run_worker();
 assert(!strstr(request_body,"after cancel") && !strstr(request_body,"hello"));
 muse_openai_chat_clear();
 const char *tool="{\\"output\\":[{\\"type\\":\\"function_call\\",\\"name\\":\\"get_news_headlines\\",\\"arguments\\":\\"{}\\",\\"call_id\\":\\"call-news-1\\"}]}";
 response=tool;next_response=valid;
 assert(muse_openai_chat_start("news please"));run_worker();
 assert(news_fetches==1 && strstr(request_body,"function_call_output") && strstr(request_body,"Live headline"));
 assert(strstr(request_body,"call-news-1") && strstr(request_body,"tool_choice"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 response="{\\"output\\":[{\\"type\\":\\"function_call\\",\\"name\\":\\"other\\",\\"arguments\\":\\"{}\\",\\"call_id\\":\\"x\\"}]}";
 assert(muse_openai_chat_start("bad tool"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed && news_fetches==1);
 muse_openai_chat_clear();
 response=valid;
 assert(muse_openai_chat_start("private prior chat"));run_worker();assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 response="{\\"output\\":[{\\"type\\":\\"message\\",\\"content\\":[{\\"type\\":\\"output_text\\",\\"text\\":\\"画像の説明\\"}]}]}";
 assert(muse_openai_vision_start());run_worker();
 assert(captures==1 && strstr(request_body,"input_image") && strstr(request_body,"data:image/jpeg;base64,/9j/2Q=="));
 assert(!strstr(request_body,"private prior chat") && !strstr(request_body,"get_news_headlines"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed && !strcmp(text,"画像の説明"));
 response=valid;assert(muse_openai_chat_start("after image"));run_worker();
 assert(!strstr(request_body,"画像の説明") && !strstr(request_body,"input_image"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 camera_missing=true;assert(muse_openai_vision_start());run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed);camera_missing=false;
 cancel_camera=true;assert(muse_openai_vision_start());run_worker();
 assert(!muse_openai_chat_reply(text,sizeof(text),&failed));
 configured=false;assert(!muse_openai_vision_start());configured=true;
 muse_openai_chat_clear();
 puts("OpenAI partial I/O, history, reset, refusal and cancellation passed");
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as directory:
            d=Path(directory);(d/'fakes.h').write_text(FAKES)
            for name in ['esp_err.h','esp_crt_bundle.h','esp_heap_caps.h','esp_http_client.h','esp_log.h',
                         'freertos/FreeRTOS.h','freertos/queue.h','freertos/semphr.h','freertos/task.h',
                         'mbedtls/platform_util.h','driver/i2c_master.h']:
                p=d/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('#include "fakes.h"\n')
            (d/'driver/i2c_master.h').write_text('typedef void *i2c_master_bus_handle_t;\n')
            (d/'sdkconfig.h').write_text('#define CONFIG_MUSE_BOARD_ESP_MOSAICO 1\n#define CONFIG_MUSE_MOSAICO_CAMERA 1\n')
            (d/'harness.c').write_text(harness)
            cjson=ROOT/'managed_components/espressif__cjson/cJSON'
            built=subprocess.run(['cc','-std=gnu11','-Wall','-Wextra','-Werror','-Wno-deprecated-declarations',
                '-fsanitize=address,undefined','-I'+str(d),'-I'+str(ROOT/'components/muse'),'-I'+str(cjson),
                str(d/'harness.c'),str(ROOT/'components/muse/muse_openai_chat.c'),str(cjson/'cJSON.c'),
                '-lm','-o',str(d/'run')],text=True,capture_output=True)
            self.assertEqual(built.returncode,0,built.stderr)
            tested=subprocess.run([str(d/'run')],text=True,capture_output=True,timeout=10)
            self.assertEqual(tested.returncode,0,tested.stderr)

if __name__=='__main__':unittest.main()
