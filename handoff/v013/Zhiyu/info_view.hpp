#pragma once
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include <ctime>
#include <cstdio>
#include <cstring>
namespace lab {
// All pointers are borrowed for a single synchronous render; no retained data.
struct InfoWeather { uint64_t stamp=0;uint16_t fields=0;uint8_t sky=0;int8_t celsius=0;int16_t feels=0,high=0,low=0;uint16_t humidity=0,rain=0,uv=0,wind=0,windDir=0;const char* condition=nullptr;const char* city=nullptr;bool extended=false,enabled=true; };
struct InfoEvent {uint64_t start=0,received=0;uint32_t duration=0;const char* title=nullptr;const char* location=nullptr;const char* notes=nullptr;const char* calendar=nullptr;};
struct InfoLocation {uint64_t stamp=0;int32_t lat=0,lon=0;const char* city=nullptr;};
struct InfoData {InfoWeather weather;InfoEvent events[6];InfoLocation location;uint8_t count=0;bool privateEnabled=false;};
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
  if(!w.stamp){center("暂无天气",100,100,head);center(w.enabled?"未同步或已过期":"天气同步关闭",100,139,body);}
  else if(calendarPage==2&&w.extended){
   left("概况",4,191,sm,96);
   left("城市",12,66,sm,90);if(w.city&&*w.city)preview(w.city,48,12,82,2,190);else right("--",188,66,sm,92);
   left("天气",12,116,sm,78);right(w.sky==1?"晴":w.sky==2?"多云":w.sky==3?"雨":"未知",188,116,sm,92);
   if(w.condition&&*w.condition)preview(w.condition,48,12,132,2,190);
   infoTime(w.stamp,offset,b,true);if(b[0]){right(b,190,165,sm,94);left("更新",10,165,sm,90);}
  }else if(calendarPage&&w.extended){
   left("文字",4,191,sm,96);
   if(w.city&&*w.city)preview(w.city,48,12,69,1,190);
   if(w.condition&&*w.condition)preview(w.condition,48,12,87,1,190);
   left("风速",12,108,sm,66);if(w.fields&64)infoDeci(b,sizeof b,w.wind,"km/h");else std::strcpy(b,"--");right(b,188,108,sm,78);
   left("风向",12,128,sm,66);if(w.fields&128)std::snprintf(b,sizeof b,"%u deg",unsigned(w.windDir));else std::strcpy(b,"--");right(b,188,128,sm,78);
   left("低/高",12,149,sm,66);if(w.fields&2)infoDeci(v,sizeof v,w.high,"C");else std::strcpy(v,"--");if(w.fields&4)infoDeci(b,sizeof b,w.low,"/");else std::strcpy(b,"--/");const size_t n=std::strlen(b);std::snprintf(b+n,sizeof b-n,"%s",v);right(b,188,149,sm,68);
   infoTime(w.stamp,offset,b,true);if(b[0]){right(b,190,165,sm,94);left("更新",10,165,sm,100);}
  }else{
   if(w.extended)left("详情",4,191,sm,96);
   std::snprintf(b,sizeof b,"%d C",int(w.celsius));center(b,55,84,head,86);
   if(w.condition&&*w.condition)preview(w.condition,48,107,69,1,191);else left(w.sky==1?"晴":w.sky==2?"多云":w.sky==3?"雨":"未知",107,69,sm,190);
   if(w.city&&*w.city)preview(w.city,48,107,86,1,191);else left(w.extended?"手机":"手机缓存",107,86,sm,190);
   // Two balanced rows of useful details; absent fields stay -- rather than guessed.
   auto metric=[&](const char*label,int x,int y,unsigned bit,int val,const char*unit){left(label,x,y,sm,x+42);if(w.fields&bit)infoDeci(v,sizeof v,val,unit);else std::strcpy(v,"--");right(v,x+84,y-1,sm,x+44);};
   metric("体感",10,108,1,w.feels,"C");metric("湿度",106,108,8,w.humidity,"%");
   if(w.fields&2)std::snprintf(v,sizeof v,"%d",int(w.high)/10);else std::strcpy(v,"--");if(w.fields&4)std::snprintf(b,sizeof b,"%d/",int(w.low)/10);else std::strcpy(b,"--/");const size_t used=std::strlen(b);std::snprintf(b+used,sizeof b-used,"%s C",v);
   left("低/高",10,129,sm,61);right(b,191,129,sm,65);
   if(w.fields&16)infoDeci(b,sizeof b,w.rain,"%");else std::strcpy(b,"--");left("降雨",10,149,sm,86);right(b,92,149,sm,43);
   if(w.fields&32)infoDeci(b,sizeof b,w.uv,"");else std::strcpy(b,"--");left("UV",106,149,sm,137);right(b,190,149,sm,140);
   infoTime(w.stamp,offset,b,true);if(b[0]){right(b,190,165,sm,94);left("更新",10,165,sm,100);}
  }
 }else if(page==Page::InfoCalendar){
  center("日历",100,43,head,104);
  const unsigned count=data.count>6?6:data.count,listPages=count>3?2:1,total=count?listPages+2*count:1;
  const unsigned sub=calendarPage<total?calendarPage:0;
  if(!count){center("暂无日程",100,100,head);center(data.privateEnabled?"未同步或已过期":"同步数据关闭",100,139,body);}
  else if(sub<listPages){
   const unsigned first=sub*3;
   left(sub+1<listPages?"后3项":"详情",4,191,sm,96);
   for(unsigned i=first;i<count&&i<first+3;++i){const auto&e=data.events[i];const int y=55+38*(i-first);
    infoTime(e.start,offset,b,true);left(b,12,y+13,sm,116);
    std::snprintf(v,sizeof v,"%lu min",(unsigned long)(e.duration/60));right(v,188,y+13,sm,117);
    if(e.title&&*e.title)preview(e.title,64,12,y+29,1,136);else left("无标题",12,y+29,sm,136);
    if(e.location&&*e.location)preview(e.location,64,140,y+29,1,188);
    if(i+1<count&&i<first+2)d.drawFastHLine(8,y+35,184,FOREGROUND_COLOR);
   }
  }else{
   const unsigned entry=(sub-listPages)/2, part=(sub-listPages)%2;const auto&e=data.events[entry];
   std::snprintf(b,sizeof b,"%u/%u",entry+1,count);left(b,10,64,sm,72);
   left(sub+1==total?"列表":part?"下一项":"备注",4,191,sm,96);
   if(!part){
    infoTime(e.start,offset,b,true);right(b,190,64,sm,76);
    if(e.title&&*e.title)preview(e.title,64,12,82,2,190);else left("无标题",12,82,sm,190);
    std::snprintf(v,sizeof v,"%lu:%02lu:%02lu",(unsigned long)(e.duration/3600),(unsigned long)(e.duration/60%60),(unsigned long)(e.duration%60));
    left("时长",12,117,sm,66);right(v,188,117,sm,80);
    left("地点",12,135,sm,70);if(e.location&&*e.location)preview(e.location,64,12,151,2,190);else right("--",188,135,sm,80);
   }else{
    if(e.calendar&&*e.calendar)preview(e.calendar,32,50,64,2,190);else right("--",188,64,sm,78);
    left("备注",12,101,sm,92);if(e.notes&&*e.notes)preview(e.notes,64,12,118,3,190);else left("--",12,118,sm,190);
    infoTime(e.received,offset,b,true);if(b[0]){left("更新",12,165,sm,77);right(b,188,165,sm,78);}
   }
  }
 }else if(page==Page::InfoLocation){
  center("定位",100,43,head,104);const auto& l=data.location;
  if(!l.stamp){center("暂无位置",100,100,head);center(data.privateEnabled?"未同步或已过期":"同步数据关闭",100,139,body);}
  else {
   if(l.city&&*l.city)preview(l.city,48,12,73,2,190);else left("城市未知",12,73,sm,190);
   left("纬度",12,112,sm,76);infoCoord(b,sizeof b,l.lat);right(b,188,112,sm,78);
   left("经度",12,134,sm,76);infoCoord(b,sizeof b,l.lon);right(b,188,134,sm,78);
   infoTime(l.stamp,offset,b,true);left("更新",12,160,sm,72);right(b,188,160,sm,74);
  }
 }
 const auto z=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.clippedPixels=d.clipAttempts+z.clipped;r.missingStaticGlyphs=z.missingStatic;r.fallbackDynamicGlyphs=z.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
