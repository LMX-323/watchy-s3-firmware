#include "../Zhiyu/weather_cache.hpp"
#include <initializer_list>
#include <cassert>
#include <cstdio>
using namespace lab;
int main(){
 WeatherReading r{}; uint64_t stamp=0;constexpr uint64_t now=1760000000;
 assert(weatherUsb("WEATHER 1760000000 1 -12",stamp,r)&&stamp==now&&r.sky==1&&r.celsius==-12);
 for(auto s:{"WEATHER 1760000000 0 -12","WEATHER 1760000000 4 12","WEATHER 1760000000 1 -91","WEATHER 1760000000 1 61","WEATHER 1760000000 1 12 extra","WEATHER 1760000000 1 1x","WEATHER 176000000 1 12","WEATHER 1760000000 1","WEATHER 1760000000 1 ","WEATHER 1760000000   1 2"})assert(!weatherUsb(s,stamp,r));
 WeatherCache cache;assert(!cache.valid(now));
 assert(weatherCode(113,-90,r)&&r.sky==1);assert(weatherCode(248,60,r)&&r.sky==2);assert(weatherCode(260,0,r)&&r.sky==2);
 assert(weatherCode(395,50,r)&&r.sky==3);assert(!weatherCode(396,50,r));assert(!weatherCode(112,50,r));
 assert(cache.put(now,now,r));assert(cache.valid(now+3599)&&!cache.valid(now+3600));
 assert(!cache.put(now-1,now,r));assert(!cache.put(now+1,now,r));
 auto j=cache.journal();WeatherCache restored;restored.restore(j,true,now+200);assert(restored.valid(now+200)&&restored.get(now+200).sky==3);
 restored.restore(j,false,now);assert(!restored.valid(now));j.celsius++;restored.restore(j,true,now);assert(!restored.valid(now));restored.restore(cache.journal(),true,now-1);assert(!restored.valid(now-1));
 puts("PASS weather provider mapping, short USB records, TTL, timestamp checks, RTC CRC/restore.");
}
