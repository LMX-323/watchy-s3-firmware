#ifndef WATCHY_V013_SHORTCUT_DATA_HPP
#define WATCHY_V013_SHORTCUT_DATA_HPP
#include "weather_cache.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace lab {
// All timestamps are UTC Unix seconds. Numeric detail units are tenths of
// original metric values, temperatures in tenths Celsius, coordinate E6.
enum ShortcutField:uint16_t {Feels=1,High=2,Low=4,Humidity=8,Rain=16,Uv=32,Wind=64,WindDirection=128,Condition=256,City=512};
struct ShortcutWeather {
 uint64_t stamp=0;uint16_t fields=0;uint8_t sky=0;int8_t celsius=0;
 int16_t feelsDeci=0,hiDeci=0,loDeci=0;
 uint16_t humidityDeci=0,rainDeci=0,uvDeci=0,windDeci=0,windDir=0;
 char condition[48]{},city[48]{};
};
struct ShortcutCalendar {
 uint64_t received=0,start=0;uint32_t durationSec=0;
 char id[40]{},title[64]{},notes[64]{},location[64]{},calendar[32]{};
};
struct ShortcutLocation {
 uint64_t stamp=0;int32_t latitudeE6=0,longitudeE6=0;char city[48]{};
};
enum class ShortcutKind:uint8_t {None,Weather,Calendar,Location};
// A narrow permission mask. Only Weather is enabled on a fresh boot;
// existing physical BLE enrollment, trust and ANCS authorization still
// govern every packet. Calendar/location share a separate explicit gate.
constexpr uint8_t ShortcutWeatherPermission=1,ShortcutPrivatePermission=2,ShortcutAllPermissions=3;
inline constexpr bool shortcutKindAllowed(uint8_t permissions,ShortcutKind kind){
 return kind==ShortcutKind::Weather?(permissions&ShortcutWeatherPermission)!=0:
  (kind==ShortcutKind::Calendar||kind==ShortcutKind::Location)?(permissions&ShortcutPrivatePermission)!=0:false;
}
inline constexpr uint32_t shortcutNextPermission(uint32_t old,uint8_t flag,bool enable){
 return ((old+4u)&~uint32_t(ShortcutAllPermissions))|
  (enable?uint8_t(old|flag)&ShortcutAllPermissions:uint8_t(old&~flag)&ShortcutAllPermissions);
}
struct ShortcutPacket {
 ShortcutKind kind=ShortcutKind::None;
 ShortcutWeather weather{};ShortcutCalendar calendar{};ShortcutLocation location{};
};
// No location or detailed data in RTC/NVS/TF; caller clears on loss of trust.
// Existing WeatherCache retains only its independently guarded summary.
class ShortcutStore {
 ShortcutWeather weather_{};ShortcutLocation location_{};
 ShortcutCalendar calendar_[6]{};uint8_t count_=0;
 static bool fresh(uint64_t t,uint64_t n,uint64_t ttl){
  return n>=1577836800ull&&n<4102444800ull&&t>=1577836800ull&&t<=n&&n-t<ttl;
 }
public:
 static constexpr uint8_t calendarCapacity=6;
 static constexpr uint64_t locationTtl=3600,calendarTtl=86400;
 void clearWeather(){weather_={};}
 void clearPrivate(){location_={};for(auto& c:calendar_)c={};count_=0;}
 void clear(){clearWeather();clearPrivate();}
 const ShortcutWeather* weather(uint64_t now)const{return WeatherCache::timed(weather_.stamp,now)&&weather_.sky<=3&&weather_.celsius>=-90&&weather_.celsius<=60?&weather_:nullptr;}
 const ShortcutLocation* location(uint64_t now)const{return fresh(location_.stamp,now,locationTtl)?&location_:nullptr;}
 uint8_t calendarCount(uint64_t now)const{
  uint8_t n=0;for(uint8_t i=0;i<count_;++i)if(calendarLive(calendar_[i],now))++n;return n;
 }
 const ShortcutCalendar* calendarAt(uint64_t now,uint8_t i)const{
  for(uint8_t j=0;j<count_;++j)if(calendarLive(calendar_[j],now)){if(!i)return &calendar_[j];--i;}
  return nullptr;
 }
 static bool calendarLive(const ShortcutCalendar& v,uint64_t n){
  return fresh(v.received,n,calendarTtl)&&v.start>=1577836800ull&&v.start<4102444800ull&&v.start+v.durationSec>=n;
 }
 bool put(const ShortcutPacket&p,uint64_t now,WeatherCache& cache){
  if(p.kind==ShortcutKind::Weather){
   const auto& w=p.weather;if(!WeatherCache::timed(w.stamp,now)||w.sky>3||w.celsius< -90||w.celsius>60||
      (weather(now)&&w.stamp<weather_.stamp)||(cache.valid(now)&&w.stamp<cache.journal().stamp))return false;
   // New phone-only cache encodes sky=0 as a valid temperature-only summary.
   // No location/condition text or private detail goes into RTC storage.
   if(!cache.put(w.stamp,now,{w.sky,w.celsius}))return false;
   weather_=w;return true;
  }
  if(p.kind==ShortcutKind::Location){
   auto& l=p.location;if(!fresh(l.stamp,now,locationTtl)||(location(now)&&l.stamp<location_.stamp)||
     l.latitudeE6< -90000000||l.latitudeE6>90000000||l.longitudeE6< -180000000||l.longitudeE6>180000000)return false;
   location_=l;return true;
  }
  if(p.kind!=ShortcutKind::Calendar||!calendarLive(p.calendar,now)||!p.calendar.id[0]||!p.calendar.title[0])return false;
  // Remove expired entries and replace exact event ID; retain earliest 6.
  auto same=[&](const ShortcutCalendar&q){return !strcmp(q.id,p.calendar.id)&&q.start==p.calendar.start&&!strcmp(q.calendar,p.calendar.calendar);};
  for(uint8_t i=0;i<count_;++i)if(same(calendar_[i])&&calendar_[i].received>p.calendar.received)return false;
  uint8_t n=0;for(uint8_t i=0;i<count_;++i){
   const auto& q=calendar_[i];if(same(q))continue;
   if(calendarLive(q,now))calendar_[n++]=q;
  }
  count_=n;uint8_t at=0;while(at<count_&&calendar_[at].start<=p.calendar.start)++at;
  if(at>=calendarCapacity)return false;
  if(count_<calendarCapacity)++count_;
  for(unsigned i=count_-1;i>at;--i)calendar_[i]=calendar_[i-1];
  calendar_[at]=p.calendar;return true;
 }
};
static_assert(sizeof(ShortcutPacket)<=512,"shortcut packet fixed bounded RAM");
static_assert(sizeof(ShortcutStore)<=2048,"shortcut store fixed bounded RAM");
}

#endif // WATCHY_V013_SHORTCUT_DATA_HPP
