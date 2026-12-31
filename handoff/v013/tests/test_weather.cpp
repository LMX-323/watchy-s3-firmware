#include "../Zhiyu/weather_cache.hpp"
#include <initializer_list>
#include <cassert>
#include <cstdio>
using namespace lab;
int main(){
 WeatherReading r{};constexpr uint64_t now=1760000000;
 WeatherCache cache;assert(!cache.valid(now));
 assert(weatherCode(113,-90,r)&&r.sky==1);assert(weatherCode(248,60,r)&&r.sky==2);assert(weatherCode(260,0,r)&&r.sky==2);
 assert(weatherCode(395,50,r)&&r.sky==3);assert(!weatherCode(396,50,r));assert(!weatherCode(112,50,r));
 assert(cache.put(now,now,r));assert(cache.valid(now+5399)&&!cache.valid(now+5400));
 assert(!cache.put(now-1,now,r));assert(!cache.put(now+1,now,r));
 auto j=cache.journal();WeatherCache restored;restored.restore(j,true,now+200);assert(restored.valid(now+200)&&restored.get(now+200).sky==3);
 restored.restore(j,false,now);assert(!restored.valid(now));j.celsius++;restored.restore(j,true,now);assert(!restored.valid(now));restored.restore(cache.journal(),true,now-1);assert(!restored.valid(now-1));
 // Pre-v2 RTC magic could have been populated by USB/WiFi; reject even correct CRC.
 j=cache.journal();j.magic=0x57454154;j.crc=weatherCrc(j);restored.restore(j,true,now);assert(!restored.valid(now));
 assert(cache.put(now+3600,now+3600,{0,-12}));assert(cache.valid(now+3600)&&cache.get(now+3600).sky==0&&cache.get(now+3600).celsius==-12);
 assert(!cache.put(now+3599,now+3600,{1,22}));auto summary=cache.journal();restored.restore(summary,true,now+9000-1);assert(restored.valid(now+8999));
 assert(!restored.valid(now+9000));restored.clear();assert(!restored.valid(now+3600)&&!restored.journal().magic);
 assert(!cache.put(now+3600,now+3600,{4,22})&&!cache.put(now+3600,now+3600,{1,-91}));
 const auto off=encodeWeatherConsent(false);assert(!decodeWeatherConsent(off,true)&&decodeWeatherConsent(off,false));auto bad=off;bad.complement^=1;assert(decodeWeatherConsent(bad,true));assert(decodeWeatherConsent(encodeWeatherConsent(true),true));
 puts("PASS phone-only weather summary magic, 90-minute TTL, unknown sky temperature, old-source isolation, CRC/time/clear.");
}
