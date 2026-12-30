#pragma once
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include <ctime>
#include <cstdio>
#include <cstring>
namespace lab {
// All pointers are borrowed for a single synchronous render; no retained data.
struct InfoWeather { uint64_t stamp=0;uint16_t fields=0;uint8_t sky=0;int8_t celsius=0;int16_t feels=0,high=0,low=0;uint16_t humidity=0,rain=0,uv=0,wind=0,windDir=0;const char* condition=nullptr;const char* city=nullptr;bool extended=false; };
struct InfoEvent {uint64_t start=0;uint32_t duration=0;const char* title=nullptr;const char* location=nullptr;};
struct InfoLocation {uint64_t stamp=0;int32_t lat=0,lon=0;const char* city=nullptr;};
struct InfoData {InfoWeather weather;InfoEvent events[6];InfoLocation location;uint8_t count=0;};
inline bool infoPage(watchy::mite::Page p){return p>=watchy::mite::Page::InfoWeather&&p<=watchy::mite::Page::InfoLocation;}
inline bool infoClock(uint64_t stamp,int32_t shift,std::tm& result){
 if(stamp<1577836800ull||stamp>4102444800ull||shift< -50400||shift>50400)return false;
 const auto t=std::time_t(int64_t(stamp)+shift);const auto* v=std::gmtime(&t);if(!v)return false;result=*v;return true;
}
inline void infoTime(uint64_t stamp,int32_t shift,char (&buf)[32],bool date){std::tm tm{};buf[0]=0;if(!infoClock(stamp,shift,tm))return;
 if(date)std::snprintf(buf,sizeof buf,"%02u/%02u %02u:%02u",unsigned(tm.tm_mon+1),unsigned(tm.tm_mday),unsigned(tm.tm_hour),unsigned(tm.tm_min));
 else std::snprintf(buf,sizeof buf,"%02u:%02u",unsigned(tm.tm_hour),unsigned(tm.tm_min));
}
inline void infoDeci(char* b,size_t n,int v,const char* unit){const unsigned a=unsigned(v<0?-v:v);std::snprintf(b,n,"%s%u.%u%s",v<0?"-":"",a/10,a%10,unit);}
inline void infoCoord(char* b,size_t n,int32_t v){const uint32_t a=uint32_t(v<0?-int64_t(v):v);std::snprintf(b,n,"%s%lu.%06lu",v<0?"-":"",(unsigned long)(a/1000000u),(unsigned long)(a%1000000u));}
inline watchy::mite_zh::RenderReport renderInfo(watchy::mite::Page page,uint8_t calendarPage,const InfoData& data,int32_t offset,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;using watchy::mite::Page;
 RenderReport r;auto& d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();const Size sm=Size::Small,body=Size::Body,head=Size::Body;
 left("首页",5,16,sm,88);right("上页",195,16,sm,115);right("下页",195,191,sm,115);
 d.drawFastHLine(8,50,184,FOREGROUND_COLOR);d.drawFastHLine(8,170,184,FOREGROUND_COLOR);
 char b[32],v[32];
 const auto pageN=unsigned(page)-unsigned(Page::InfoWeather)+1;std::snprintf(b,sizeof b,"%u/3",pageN);right(b,191,42,sm,160);
 if(page==Page::InfoWeather){
  center("天气",100,43,head,104);const auto&w=data.weather;
  if(!w.stamp){center("暂无天气",100,100,head);center("未同步或已过期",100,139,body);}
  else if(calendarPage&&w.extended){
   left("概况",4,191,sm,96);
   if(w.city&&*w.city)preview(w.city,48,12,69,1,190);
   if(w.condition&&*w.condition)preview(w.condition,48,12,87,1,190);
   left("风速",12,108,sm,66);if(w.fields&64)infoDeci(b,sizeof b,w.wind,"km/h");else std::strcpy(b,"--");right(b,188,108,sm,78);
   left("风向",12,128,sm,66);if(w.fields&128)std::snprintf(b,sizeof b,"%u deg",unsigned(w.windDir));else std::strcpy(b,"--");right(b,188,128,sm,78);
   left("低/高",12,149,sm,66);if((w.fields&6)==6){infoDeci(v,sizeof v,w.high,"C");infoDeci(b,sizeof b,w.low,"/");const size_t n=std::strlen(b);std::snprintf(b+n,sizeof b-n,"%s",v);}else std::strcpy(b,"--");right(b,188,149,sm,68);
   infoTime(w.stamp,offset,b,false);if(b[0]){right(b,190,165,sm,120);left("更新",10,165,sm,100);}
  }else{
   if(w.extended)left("详情",4,191,sm,96);
   std::snprintf(b,sizeof b,"%d C",int(w.celsius));center(b,55,84,head,86);
   if(w.condition&&*w.condition)preview(w.condition,48,107,69,1,191);else left(w.sky==1?"晴":w.sky==2?"多云":w.sky==3?"雨":"未知",107,69,sm,190);
   if(w.city&&*w.city)preview(w.city,48,107,86,1,191);else left(w.extended?"手机":"网络",107,86,sm,190);
   // Two balanced rows of useful details; absent fields stay -- rather than guessed.
   auto metric=[&](const char*label,int x,int y,unsigned bit,int val,const char*unit){left(label,x,y,sm,x+42);if(w.fields&bit)infoDeci(v,sizeof v,val,unit);else std::strcpy(v,"--");right(v,x+84,y-1,sm,x+44);};
   metric("体感",10,108,1,w.feels,"C");metric("湿度",106,108,8,w.humidity,"%");
   if((w.fields&6)==6)std::snprintf(b,sizeof b,"%d/%d C",int(w.low)/10,int(w.high)/10);else std::strcpy(b,"--");
   left("低/高",10,129,sm,61);right(b,191,129,sm,65);
   if(w.fields&16)infoDeci(b,sizeof b,w.rain,"%");else std::strcpy(b,"--");left("降雨",10,149,sm,86);right(b,92,149,sm,43);
   if(w.fields&32)infoDeci(b,sizeof b,w.uv,"");else std::strcpy(b,"--");left("UV",106,149,sm,137);right(b,190,149,sm,140);
   infoTime(w.stamp,offset,b,false);if(b[0]){right(b,190,165,sm,120);left("更新",10,165,sm,100);}
  }
 }else if(page==Page::InfoCalendar){
  center("日历",100,43,head,104);
  const unsigned first=calendarPage&&data.count>3?3:0;
  if(!data.count){center("暂无日程",100,100,head);center("未同步或已过期",100,139,body);}
  else {
   if(data.count>3)left(first?"前3项":"后3项",4,191,sm,96);
   for(unsigned i=first;i<data.count&&i<first+3&&i<6;++i){const auto&e=data.events[i];const int y=55+38*(i-first);
    infoTime(e.start,offset,b,true);left(b,12,y+13,sm,116);
    std::snprintf(v,sizeof v,"%lu min",(unsigned long)(e.duration/60));right(v,188,y+13,sm,117);
    if(e.title&&*e.title)preview(e.title,64,12,y+29,1,136);else left("无标题",12,y+29,sm,136);
    if(e.location&&*e.location)preview(e.location,64,140,y+29,1,188);
    if(i+1<data.count&&i<first+2)d.drawFastHLine(8,y+35,184,FOREGROUND_COLOR);
   }
  }
 }else if(page==Page::InfoLocation){
  center("定位",100,43,head,104);const auto& l=data.location;
  if(!l.stamp){center("暂无位置",100,100,head);center("未同步或已过期",100,139,body);}
  else {
   if(l.city&&*l.city)preview(l.city,48,12,73,1,190);else left("城市未知",12,73,sm,190);
   left("纬度",12,99,sm,76);infoCoord(b,sizeof b,l.lat);right(b,188,99,sm,78);
   left("经度",12,123,sm,76);infoCoord(b,sizeof b,l.lon);right(b,188,123,sm,78);
   infoTime(l.stamp,offset,b,true);left("更新",12,151,sm,72);right(b,188,151,sm,74);
  }
 }
 const auto z=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.clippedPixels=d.clipAttempts+z.clipped;r.missingStaticGlyphs=z.missingStatic;r.fallbackDynamicGlyphs=z.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
