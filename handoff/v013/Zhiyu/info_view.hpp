#pragma once
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include "Images/menu_icons.h"
#include <ctime>
#include <cstdio>
#include <cstring>
namespace lab {
// All pointers are borrowed for a single synchronous render; no retained data.
struct InfoWeather { uint64_t stamp=0;uint16_t fields=0;uint8_t sky=0;int8_t celsius=0;int16_t feels=0,high=0,low=0;uint16_t humidity=0,rain=0,uv=0,wind=0,windDir=0;const char* condition=nullptr;const char* city=nullptr;bool extended=false,enabled=true; };
struct InfoEvent {uint64_t start=0,received=0;uint32_t duration=0;const char* title=nullptr;const char* location=nullptr;const char* notes=nullptr;const char* calendar=nullptr;};
struct InfoLocation {uint64_t stamp=0;int32_t lat=0,lon=0;const char* city=nullptr;};
struct InfoData {InfoWeather weather;InfoEvent events[6];InfoLocation location;uint8_t count=0;bool privateEnabled=false;};
static_assert(unsigned(watchy::mite::Page::InfoWeather)==10&&unsigned(watchy::mite::Page::InfoLocation)==12,"D67 information family IDs");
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

// 200x200 one-bit industrial information page. Shared MiteOS assets and
// existing bitmap CJK/monospaced ASCII; no network, refresh or heap allocation.
inline void infoDash(int x,int y,int w){
 for(int i=0;i<w;i+=4)mDisplay.drawFastHLine(x+i,y,(w-i<2?w-i:2),FOREGROUND_COLOR);
}
inline void infoIcon(const uint8_t* bits,int x,int y){
 mDisplay.drawBitmap(x,y,bits,20,20,FOREGROUND_COLOR);
}
inline void infoMore(const char* label){
 infoIcon(icon_switch,5,175);watchy::mite_zh::left(label,27,191,watchy::mite_zh::Size::Small,78);
}
inline void infoUpdated(uint64_t stamp,int32_t offset){
 char t[32],b[32];infoTime(stamp,offset,t,false);
 if(t[0]){std::snprintf(b,sizeof b,"%s更新",t);watchy::mite_zh::infoNativeLine(b,sizeof b,60,140,191,watchy::mite_zh::InfoFace::OpticalSmall,watchy::mite_zh::InfoAlign::Center);}
}
inline void infoFormat(char* b,size_t n,int v,const char* unit){
 if(v%10==0)std::snprintf(b,n,"%d%s",v/10,unit);else infoDeci(b,n,v,unit);
}
inline void infoField(char* b,size_t n,const InfoWeather&w,unsigned bit,int value,const char*unit){
 if(w.fields&bit)infoFormat(b,n,value,unit);else std::snprintf(b,n,"--");
}
inline void infoPair(char* b,size_t n,const char* a,const char* z){
 std::snprintf(b,n,"%s/%s",a,z);
}
inline const char* infoSky(uint8_t sky){
 return sky==1?"晴":sky==2?"多云":sky==3?"雨":"未知";
}
inline const char* infoDirection(unsigned degrees){
 static const char* const dir[]={"北","东北","东","东南","南","西南","西","西北"};
 return dir[((degrees+22u)/45u)%8u];
}
inline bool infoDisk(int x,int y,int cx,int cy,int r){
 const int dx=x-cx,dy=y-cy;return dx*dx+dy*dy<=r*r;
}
inline void infoWeatherIcon(uint8_t sky,bool night,int x,int y){
 // Small monochrome pictograms. The moon is a display-time illustration,
 // not an extra weather field. No unknown value is rendered as sunshine.
 auto& d=mDisplay;
 if(sky==1&&night){
  for(int j=0;j<44;++j)for(int i=0;i<44;++i)
   if(infoDisk(i,j,22,22,20)&&!infoDisk(i,j,13,11,18))d.drawPixel(x+i,y+j,FOREGROUND_COLOR);
 }else if(sky==1){
  for(int j=0;j<44;++j)for(int i=0;i<44;++i){
   const int a=i-22,b=j-22,q=a*a+b*b;
   if(q<=112||(q>=230&&q<=400&&(a>=-1&&a<=1||b>=-1&&b<=1||a-b>=-1&&a-b<=1||a+b>=-1&&a+b<=1)))d.drawPixel(x+i,y+j,FOREGROUND_COLOR);
  }
 }else if(sky==2||sky==3){
  for(int j=0;j<34;++j)for(int i=0;i<44;++i)
   if(infoDisk(i,j,14,20,10)||infoDisk(i,j,24,13,12)||infoDisk(i,j,33,21,10)||(i>=14&&i<=33&&j>=19&&j<=30))d.drawPixel(x+i,y+j,FOREGROUND_COLOR);
  if(sky==3)for(int i=8;i<40;i+=11)for(int j=0;j<8;++j)d.drawPixel(x+i-j/2,y+34+j,FOREGROUND_COLOR);
 }else watchy::mite_zh::center("?",x+22,y+31,watchy::mite_zh::Size::Heading,42);
}
inline void infoDateLabel(uint64_t stamp,int32_t offset,char (&b)[32]){
 std::tm t{};b[0]=0;if(!infoClock(stamp,offset,t))return;
 static const char* const wd[]={"日","一","二","三","四","五","六"};
 std::snprintf(b,sizeof b,"%u月%u日 周%s",unsigned(t.tm_mon+1),unsigned(t.tm_mday),wd[t.tm_wday]);
}
inline bool infoSameDate(uint64_t a,uint64_t b,int32_t offset){
 std::tm x{},y{};return infoClock(a,offset,x)&&infoClock(b,offset,y)&&x.tm_year==y.tm_year&&x.tm_yday==y.tm_yday;
}
inline watchy::mite_zh::RenderReport renderInfo(watchy::mite::Page page,uint8_t calendarPage,const InfoData& data,int32_t offset,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;using watchy::mite::Page;
 RenderReport r;auto& d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();const Size sm=Size::Small,hd=Size::Heading;
 infoIcon(icon_home,5,5);left("首页",27,21,sm,58);
 infoIcon(icon_up,175,5);right("上页",173,21,sm,142);
 infoIcon(icon_down,175,175);right("下页",173,191,sm,142);
 const char* title=page==Page::InfoWeather?"天气":page==Page::InfoCalendar?"日历":"定位";
 infoNativeLine(title,16,66,102,21,InfoFace::OpticalSmall,InfoAlign::Right);
 char b[64],a[32],z[32],stamp[32];
 std::snprintf(b,sizeof b,"%u/3",unsigned(page)-unsigned(Page::InfoWeather)+1);
 infoNativeLine(b,sizeof b,106,139,21,InfoFace::OpticalSmall,InfoAlign::Left); // black on white
 infoDash(8,27,184);infoDash(8,173,184);
 auto empty=[&](const char* what,const char* why){
  infoNativeLine("?",16,55,145,91,InfoFace::Large,InfoAlign::Center);center(what,100,122,sm,176);center(why,100,144,sm,176);
 };
 if(page==Page::InfoWeather){
  const auto&w=data.weather;
  if(!w.stamp){infoNativeLine("?",16,55,145,86,InfoFace::Large,InfoAlign::Center);center("暂无天气",100,116,sm,176);center(w.enabled?"未同步或已过期":"天气同步关闭",100,138,sm,176);}
  else if(calendarPage==2&&w.extended){
   infoMore("概况");left("城市",10,46,sm,80);
   if(w.city&&*w.city)preview(w.city,48,10,64,2,190);else left("--",10,64,sm,190);
   infoDash(10,85,180);left("天气",10,102,sm,90);
   if(w.condition&&*w.condition)preview(w.condition,48,10,120,3,190);else left(infoSky(w.sky),10,120,sm,190);
   infoUpdated(w.stamp,offset);
  }else if(calendarPage==1&&w.extended){
   infoMore("文字");if(w.city&&*w.city)preview(w.city,48,10,47,1,101);else left("城市未知",10,47,sm,101);
   if(w.condition&&*w.condition)preview(w.condition,48,108,47,1,190);else left(infoSky(w.sky),108,47,sm,190);
   auto row=[&](const char*label,const char*value,int y,bool line){
    left(label,10,y,sm,90);right(value,190,y,sm,92);if(line)infoDash(10,y+5,180);
   };
   std::snprintf(a,sizeof a,"%d°C",int(w.celsius));infoField(z,sizeof z,w,1,w.feels,"°C");infoPair(b,sizeof b,a,z);row("当前/体感",b,66,true);
   infoField(a,sizeof a,w,4,w.low,"°C");infoField(z,sizeof z,w,2,w.high,"°C");infoPair(b,sizeof b,a,z);row("最低/最高",b,88,true);
   infoField(a,sizeof a,w,8,w.humidity,"%");infoField(z,sizeof z,w,16,w.rain,"%");infoPair(b,sizeof b,a,z);row("湿度/降水",b,110,true);
   infoField(a,sizeof a,w,64,w.wind,"km/h");infoPair(b,sizeof b,a,(w.fields&128)?infoDirection(w.windDir):"--");row("风速/风向",b,132,true);
   if(w.fields&128)std::snprintf(a,sizeof a,"%u°",unsigned(w.windDir));else std::strcpy(a,"--");
   infoField(z,sizeof z,w,32,w.uv,"");infoPair(b,sizeof b,a,z);row("方位角/UV",b,154,false);
   infoUpdated(w.stamp,offset);
  }else{
   if(w.extended)infoMore("详情");
   if(w.city&&*w.city)preview(w.city,48,12,47,1,190);else left("城市未知",12,47,sm,190);
   std::tm time{};const bool night=infoClock(w.stamp,offset,time)&&(time.tm_hour<6||time.tm_hour>=18);
   infoWeatherIcon(w.sky,night,24,64);
   std::snprintf(b,sizeof b,"%d",int(w.celsius));
   // Numeric temperature is right-aligned; unit and condition share the
   // adjacent narrow column, like superscript and lower-right subscript.
   infoNativeLine(b,sizeof b,65,139,106,InfoFace::WeatherBig,InfoAlign::Right);
   infoNativeLine("°C",16,144,187,77,InfoFace::Medium,InfoAlign::Left);
   if(w.condition&&*w.condition)infoNativeLine(w.condition,48,144,187,106,InfoFace::Medium,InfoAlign::Left);
   else infoNativeLine(infoSky(w.sky),16,144,187,106,InfoFace::Medium,InfoAlign::Left);
   d.drawFastVLine(68,132,37,FOREGROUND_COLOR);d.drawFastVLine(131,132,37,FOREGROUND_COLOR);
   center("温度范围",37,144,sm,62);center("体感温度",100,144,sm,62);center("降水概率",163,144,sm,62);
   if(w.fields&4)std::snprintf(a,sizeof a,"%d",int(w.low)/10);else std::strcpy(a,"--");
   if(w.fields&2)std::snprintf(z,sizeof z,"%d",int(w.high)/10);else std::strcpy(z,"--");
   std::snprintf(b,sizeof b,"%s~%s°C",a,z);infoNativeLine(b,sizeof b,8,65,166,InfoFace::Compact,InfoAlign::Center);
   infoField(b,sizeof b,w,1,w.feels,"°C");infoNativeLine(b,sizeof b,72,128,166,InfoFace::Compact,InfoAlign::Center);
   infoField(b,sizeof b,w,16,w.rain,"%");infoNativeLine(b,sizeof b,135,191,166,InfoFace::Compact,InfoAlign::Center);
   infoUpdated(w.stamp,offset);
  }
 }else if(page==Page::InfoCalendar){
  const unsigned count=data.count>6?6:data.count,listPages=count>3?2:1,total=count?listPages+2*count:1;
  const unsigned sub=calendarPage<total?calendarPage:0;
  if(!count)empty("暂无日程",data.privateEnabled?"未同步或已过期":"同步数据关闭");
  else if(sub<listPages){
   const unsigned first=sub*3;bool oneDay=true;
   for(unsigned i=first+1;i<count&&i<first+3;++i)if(!infoSameDate(data.events[first].start,data.events[i].start,offset))oneDay=false;
   if(oneDay){infoDateLabel(data.events[first].start,offset,stamp);left(stamp,10,49,sm,190);}
   else left("日程",10,49,sm,190);
   infoMore(sub+1<listPages?"后3项":"详情");
   std::snprintf(b,sizeof b,"%u/%u",sub+1,listPages);center(b,100,191,sm,54);
   d.drawFastVLine(77,57,108,FOREGROUND_COLOR);
   for(unsigned i=first;i<count&&i<first+3;++i){const auto&e=data.events[i];const int y=57+38*(i-first);
    infoTime(e.start,offset,stamp,false);infoNativeLine(stamp,sizeof stamp,10,74,y+22,InfoFace::Large,InfoAlign::Left);
    if(!oneDay){std::tm tm{};if(infoClock(e.start,offset,tm)){std::snprintf(b,sizeof b,"%02u/%02u",unsigned(tm.tm_mon+1),unsigned(tm.tm_mday));left(b,12,y+32,sm,75);}}
    if(e.title&&*e.title)preview(e.title,64,83,y+14,1,190);else left("无标题",83,y+14,sm,190);
    std::snprintf(b,sizeof b,"%lu 分钟",(unsigned long)(e.duration/60));left(b,83,y+30,sm,190);
    if(i+1<count&&i<first+2)infoDash(10,y+34,178);
   }
  }else{
   const unsigned entry=(sub-listPages)/2,part=(sub-listPages)%2;const auto&e=data.events[entry];
   infoMore(sub+1==total?"列表":part?"下一项":"备注");
   std::snprintf(b,sizeof b,"%u/%u",entry+1,count);center(b,100,191,sm,54);
   if(!part){
    if(e.title&&*e.title){size_t n=0;while(n<64&&e.title[n])++n;if(previewLineEnd(e.title,64,0,88)==n)infoNativeLine(e.title,64,10,190,64,InfoFace::Large,InfoAlign::Left);else preview(e.title,64,10,50,2,190);}else left("无标题",10,50,sm,190);
    infoTime(e.start,offset,stamp,true);left(stamp,10,85,sm,190);
    infoDash(10,93,180);
    std::snprintf(b,sizeof b,"%lu:%02lu:%02lu",(unsigned long)(e.duration/3600),(unsigned long)(e.duration/60%60),(unsigned long)(e.duration%60));
    left("时长",10,110,sm,74);left(b,82,110,sm,190);
    left("地点",10,128,sm,74);if(e.location&&*e.location)preview(e.location,64,82,128,2,190);else left("--",82,128,sm,190);
    left("日历",10,163,sm,74);if(e.calendar&&*e.calendar)preview(e.calendar,32,82,163,1,190);else left("--",82,163,sm,190);
   }else{
    left("日历",10,48,sm,70);
    if(e.calendar&&*e.calendar)preview(e.calendar,32,82,48,2,190);else left("--",82,48,sm,190);
    infoDash(10,72,180);
    left("备注",10,89,sm,74);if(e.notes&&*e.notes)preview(e.notes,64,10,105,4,190);else left("--",10,105,sm,190);
    infoTime(e.received,offset,stamp,true);if(stamp[0]){left("更新",10,167,sm,74);right(stamp,190,167,sm,82);}
   }
  }
 }else if(page==Page::InfoLocation){
  const auto& l=data.location;
  if(!l.stamp)empty("暂无位置",data.privateEnabled?"未同步或已过期":"同步数据关闭");
  else{
   if(l.city&&*l.city){size_t n=0;while(n<48&&l.city[n])++n;if(previewLineEnd(l.city,48,0,176)<n)preview(l.city,48,12,73,2,188);else infoNativeLine(l.city,48,12,188,88,InfoFace::Large,InfoAlign::Center);}else center("城市未知",100,88,sm,176);
   left("纬度",16,124,sm,69);infoCoord(b,sizeof b,l.lat);std::strcat(b,"°");infoNativeLine(b,sizeof b,70,185,124,InfoFace::Medium,InfoAlign::Right);
   infoDash(12,134,176);
   left("经度",16,154,sm,69);infoCoord(b,sizeof b,l.lon);std::strcat(b,"°");infoNativeLine(b,sizeof b,70,185,154,InfoFace::Medium,InfoAlign::Right);
   infoUpdated(l.stamp,offset);
  }
 }
 const auto zstats=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.clippedPixels=d.clipAttempts+zstats.clipped;r.missingStaticGlyphs=zstats.missingStatic;r.fallbackDynamicGlyphs=zstats.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
