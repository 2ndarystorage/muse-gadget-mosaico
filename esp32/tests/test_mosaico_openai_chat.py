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
        harness=harness.replace('length_override:strlen(response)', 'length_override:(int64_t)strlen(response)')
        harness=harness.replace('static const char *response;', 'static const char *response, *next_response;')
        harness=harness.replace('static char request_body[2048];','static char request_body[16384];')
        harness=harness.replace('int esp_http_client_cleanup(void *p) {(void)p;return 0;}', 'int esp_http_client_cleanup(void *p) {(void)p;if(next_response){response=next_response;next_response=NULL;}return 0;}')
        old='assert(!strcmp(cfg->url,provider==1 ? "https://api.openai.com/v1/audio/speech" : "https://texttospeech.googleapis.com/v1/text:synthesize"));'
        harness=harness.replace(old, 'assert(!strcmp(cfg->url,provider==2 && !expect_vision ? "https://api.anthropic.com/v1/messages" : provider==3 && !expect_vision ? "https://api.deepseek.com/chat/completions" : provider==4 && !expect_vision ? "https://api.z.ai/api/paas/v4/chat/completions" : provider==5 && !expect_vision ? qwen_url : provider==6 && !expect_vision ? "https://generativelanguage.googleapis.com/v1beta/openai/chat/completions" : "https://api.openai.com/v1/responses"));')
        harness=harness.replace('static int provider;','static int provider; static const char *qwen_url; static bool expect_vision, claude_key_seen, claude_version_seen;')
        harness=harness.replace('if (!strcmp(name,"Authorization"))', 'if (!strcmp(name,"x-api-key")) {assert(!strcmp(value,"claude-test-key"));claude_key_seen=true;} if (!strcmp(name,"anthropic-version")) {assert(!strcmp(value,"2023-06-01"));claude_version_seen=true;} if (!strcmp(name,"Authorization"))')
        harness=harness.replace('"Bearer test-openai-key"', 'provider==3 && !expect_vision ? "Bearer deepseek-test-key" : provider==4 && !expect_vision ? "Bearer glm-test-key" : provider==5 && !expect_vision ? "Bearer qwen-test-key" : provider==6 && !expect_vision ? "Bearer gemini-test-key" : "Bearer test-openai-key"')
        harness+='''
static int captures;static bool camera_missing,cancel_camera;
bool mosaico_camera_capture(char **jpeg,const char **error) {captures++;if(camera_missing){*jpeg=NULL;*error="no camera";return false;}*jpeg=strdup("/9j/2Q==");*error=NULL;if(cancel_camera){cancel_camera=false;muse_openai_chat_cancel();}return true;}
#include "muse_news.h"
static int news_fetches;
bool muse_news_fetch(muse_news_result_t *r) {memset(r,0,sizeof(*r));r->count=1;strcpy(r->items[0].title,"Live headline");strcpy(r->items[0].link,"https://example.com/news");news_fetches++;return true;}

int muse_settings_chat_provider(void) {return provider;}
static int region;
bool muse_settings_gemini_configured(void) {return configured;}
void muse_settings_gemini_key(char *out,size_t n) {snprintf(out,n,"gemini-test-key");}
bool muse_settings_glm_configured(void) {return configured;}
void muse_settings_glm_key(char *out,size_t n) {snprintf(out,n,"glm-test-key");}
bool muse_settings_qwen_ready(void) {return configured;}
void muse_settings_qwen_key(char *out,size_t n) {snprintf(out,n,"qwen-test-key");}
void muse_settings_qwen_workspace(char *out,size_t n) {snprintf(out,n,"llm-test");}
void muse_settings_qwen_model(char *out,size_t n) {snprintf(out,n,"qwen-plus");}
int muse_settings_qwen_region(void) {return region;}
bool muse_settings_deepseek_configured(void) {return configured;}
void muse_settings_deepseek_key(char *out,size_t n) {snprintf(out,n,"deepseek-test-key");}
bool muse_settings_claude_configured(void) {return configured;}
void muse_settings_claude_key(char *out,size_t n) {snprintf(out,n,"claude-test-key");}
void muse_settings_claude_model(char *out,size_t n) {snprintf(out,n,"claude-haiku-4-5");}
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
 provider=2;
 response="{\\"content\\":[{\\"type\\":\\"thinking\\",\\"thinking\\":\\"hidden\\"},{\\"type\\":\\"text\\",\\"text\\":\\"こんにちは\\"}]}";
 assert(muse_openai_chat_start("Claude first"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed && !strcmp(text,"こんにちは"));
 assert(claude_key_seen && claude_version_seen);
 assert(strstr(request_body,"\\"messages\\"") && strstr(request_body,"\\"max_tokens\\":384"));
 assert(strstr(request_body,"claude-haiku-4-5") && !strstr(request_body,"get_news_headlines"));
 assert(muse_openai_chat_start("Claude second"));run_worker();
 assert(strstr(request_body,"Claude first") && strstr(request_body,"こんにちは"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 status=401;assert(muse_openai_chat_start("Claude denied"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed);
 muse_openai_chat_status(state,sizeof(state));assert(!strcmp(state,"Claude HTTP 401"));
 status=400;response="{\\"error\\":{\\"message\\":\\"Your credit balance is too low\\"}}";
 assert(muse_openai_chat_start("Claude balance test"));run_worker();
 muse_openai_chat_status(state,sizeof(state));assert(!strcmp(state,"Claude 400: API balance too low"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed);
 status=200;expect_vision=true;response=valid;
 assert(muse_openai_vision_start());run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 assert(strstr(request_body,"input_image") && !strstr(request_body,"Claude second"));
 expect_vision=false;provider=3;
 response="{\\"choices\\":[{\\"message\\":{\\"content\\":\\"こんにちは\\"}}]}";
 assert(muse_openai_chat_start("DeepSeek first"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed && !strcmp(text,"こんにちは"));
 assert(strstr(request_body,"deepseek-flash") && strstr(request_body,"\\"thinking\\":{\\"type\\":\\"disabled\\"}"));
 assert(!strstr(request_body,"Claude first") && strstr(request_body,"\\"role\\":\\"system\\""));
 assert(muse_openai_chat_start("DeepSeek second"));run_worker();
 assert(strstr(request_body,"DeepSeek first") && muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 provider=4;
 response="{\\"choices\\":[{\\"message\\":{\\"content\\":\\"こんにちは\\",\\"reasoning_content\\":\\"ignore this field\\"}}]}";
 assert(muse_openai_chat_start("GLM test"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed && strstr(request_body,"glm-5.4"));
 assert(!strcmp(text,"こんにちは"));
 assert(strstr(request_body,"\\"thinking\\":{\\"type\\":\\"enabled\\",\\"clear_thinking\\":true}"));
 assert(strstr(request_body,"\\"reasoning_effort\\":\\"low\\"") && strstr(request_body,"\\"max_tokens\\":2048"));
 status=429;
 const char *glm_success = response;
 response="{\\"error\\":{\\"code\\":\\"1113\\"}}";
 assert(muse_openai_chat_start("GLM balance test"));run_worker();
 muse_openai_chat_status(state,sizeof(state));assert(!strcmp(state,"GLM 1113: API balance too low"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed);
 status=200;response=glm_success;provider=5;
 qwen_url="https://llm-test.ap-northeast-1.maas.aliyuncs.com/compatible-mode/v1/chat/completions";
 assert(muse_openai_chat_start("Tokyo test"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 assert(strstr(request_body,"qwen-plus") && strstr(request_body,"\\"enable_thinking\\":false") && !strstr(request_body,"GLM test"));
 region=2;qwen_url="https://llm-test.us-east-1.maas.aliyuncs.com/compatible-mode/v1/chat/completions";
 assert(muse_openai_chat_start("Virginia test"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed);
 provider=6;
 assert(muse_openai_chat_start("Gemini test"));run_worker();
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && !failed && !strcmp(text,"こんにちは"));
 assert(strstr(request_body,"gemini-helium") && strstr(request_body,"\\"reasoning_effort\\":\\"minimal\\""));
 assert(!strstr(request_body,"Virginia test") && !strstr(request_body,"\\"thinking\\""));
 puts("OpenAI partial I/O, history, reset, refusal and cancellation passed");
 status=-1;
 assert(muse_openai_chat_start("Gemini transport test"));run_worker();
 muse_openai_chat_status(state,sizeof(state));assert(!strcmp(state,"Gemini response unavailable"));
 assert(muse_openai_chat_reply(text,sizeof(text),&failed) && failed);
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
