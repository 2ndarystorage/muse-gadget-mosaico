"""Validate official forecast parsing and malformed input on the host."""
from pathlib import Path
import subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
class WeatherTest(unittest.TestCase):
 def test_forecast_dates_area_and_invalid_payloads(self):
  program=r'''
#include "muse_news.h"
#include <assert.h>
#include <string.h>
int main(void){
 muse_news_result_t r;
 assert(muse_news_weather_parse("[{\"timeSeries\":[{\"timeDefines\":[\"2026-12-11T05:00:00+09:00\",\"2026-12-12T00:00:00+09:00\"],\"areas\":[{\"area\":{\"name\":\"東部\"},\"weathers\":[\"晴れ\",\"くもり\"]}]}]}]",&r));
 assert(r.count==2 && strstr(r.items[0].title,"12月11日。東部") && strstr(r.items[1].title,"くもり"));
 assert(!muse_news_weather_parse("bad",&r));assert(!muse_news_weather_parse("[]",&r));
 assert(!muse_news_weather_parse("[{\"timeSeries\":[{\"timeDefines\":[\"2026-99-99\"],\"areas\":[{\"weathers\":[\"晴れ\"]}]}]}]",&r));
 return 0;
}
'''
  with tempfile.TemporaryDirectory() as t:
   d=Path(t);(d/'h.c').write_text(program)
   cj=ROOT/'managed_components/espressif__cjson/cJSON'
   subprocess.run(['cc','-fsanitize=address,undefined','-I'+str(ROOT/'components/muse'),'-I'+str(cj),str(d/'h.c'),str(ROOT/'components/muse/muse_news_weather.c'),str(cj/'cJSON.c'),'-o',str(d/'run')],check=True,capture_output=True)
   subprocess.run([str(d/'run')],check=True,capture_output=True)
