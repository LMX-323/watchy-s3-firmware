#include "info_view.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace watchy;
using namespace lab;
static void render(mite::Page page,uint8_t sub,const InfoData& d,const char* name){
 hal::Frame f;const auto r=renderInfo(page,sub,d,8*3600,f);
 if(!r.rendered)std::fprintf(stderr,"render fail %s clip=%u missing=%u forbidden=%u\n",name,r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);
 assert(r.rendered&&r.clippedPixels==0&&r.missingStaticGlyphs==0&&r.forbiddenCalls==0);
 // Two fixed dashed separators and non-reversed page area on every pane.
 assert(f.ink(8,27)&&f.ink(9,27)&&!f.ink(10,27)&&f.ink(8,173)&&!f.ink(10,173));
 assert(!f.ink(105,6)&&!f.ink(131,6));
 // Compact page fraction slash must not protrude above navigation.
 for(int y=0;y<9;++y)for(int x=66;x<139;++x)assert(!f.ink(x,y));
 if(!std::strcmp(name,"weather-short")){
  // Header title/count aligned at common ink floor, number right of icon,
  // °C upper right and condition lower right occupy a separate column.
  int right=-1,bottom=-1;for(int y=55;y<120;++y)for(int x=65;x<139;++x)if(f.ink(x,y)){if(x>right)right=x;if(y>bottom)bottom=y;}
  assert(right==138&&bottom==105);
  bool upperUnit=false,lowerCondition=false;
  for(int y=58;y<78;++y)for(int x=144;x<188;++x)upperUnit|=f.ink(x,y);
  for(int y=89;y<107;++y)for(int x=144;x<188;++x)lowerCondition|=f.ink(x,y);
  assert(upperUnit&&lowerCondition);
 }
 if(!std::strcmp(name,"weather-empty")){int maxY=-1;for(int y=50;y<100;++y)for(int x=70;x<130;++x)if(f.ink(x,y))maxY=y;assert(maxY>0&&maxY<=86);}
 if(!std::strcmp(name,"calendar-a")){for(int row=0;row<3;++row){int bottom=-1;for(int y=57+38*row;y<89+38*row;++y)for(int x=10;x<74;++x)if(f.ink(x,y))bottom=y;assert(bottom==78+38*row);}}
 const char* dir=std::getenv("INFO_RENDER_DIR");if(dir){char out[256];std::snprintf(out,sizeof out,"%s/%s.pgm",dir,name);auto file=std::fopen(out,"wb");assert(file);std::fprintf(file,"P5\n200 200\n255\n");for(int y=0;y<200;y++)for(int x=0;x<200;x++)std::fputc(f.ink(x,y)?0:255,file);std::fclose(file);}
}
int main(){using P=mite::Page;using A=mite2::Action;State s;mite::Peripherals p;mite2::Navigator n;
 assert(n.hints(s,p).get(Button::Up)==A::ShortcutInfo);
 n.dispatch(Button::Up,s,p);assert(n.state().page==P::InfoWeather);
 p.infoWeatherDetail=true;assert(n.hints(s,p).get(Button::Menu)==A::InfoMore);n.dispatch(Button::Menu,s,p);assert(n.state().calendarPage==1);n.dispatch(Button::Menu,s,p);assert(n.state().calendarPage==2);n.dispatch(Button::Menu,s,p);assert(n.state().calendarPage==0);
 n.dispatch(Button::Up,s,p);assert(n.state().page==P::InfoLocation);
 n.dispatch(Button::Down,s,p);assert(n.state().page==P::InfoWeather);
 n.dispatch(Button::Down,s,p);assert(n.state().page==P::InfoCalendar);
 const auto rev=n.state().revision;n.dispatch(Button::Menu,s,p);assert(n.state().revision==rev);
 p.infoCalendarCount=6;for(unsigned i=1;i<14;++i){n.dispatch(Button::Menu,s,p);assert(n.state().calendarPage==i);}n.dispatch(Button::Menu,s,p);assert(n.state().calendarPage==0);
 n.dispatch(Button::Down,s,p);assert(n.state().page==P::InfoLocation);n.dispatch(Button::Down,s,p);assert(n.state().page==P::InfoWeather);
 n.dispatch(Button::Back,s,p);assert(n.state().page==P::Home);
 n.dispatch(Button::Menu,s,p);assert(n.state().page==P::Grid);n.dispatch(Button::Down,s,p);n.dispatch(Button::Down,s,p);n.dispatch(Button::Menu,s,p);assert(n.state().page==P::Task);
 n.home(s,p);assert(n.state().page==P::Home);n.dispatch(Button::Up,s,p,mite2::Gate::Locked);assert(n.state().page==P::Home);
 mite2::Navigator noShortcuts(false);assert(noShortcuts.hints(s,p).get(Button::Up)==A::None);noShortcuts.dispatch(Button::Up,s,p);assert(noShortcuts.state().page==P::Home);
 n.dispatch(Button::Up,s,p);p.health.phase=mite::HealthPhase::Measuring;n.reconcile(s,p);assert(n.state().page==P::Health);
 InfoData d;render(P::InfoWeather,0,d,"weather-empty");render(P::InfoCalendar,0,d,"calendar-empty");render(P::InfoLocation,0,d,"location-empty");
 d.weather.stamp=1798588800;d.weather.sky=2;d.weather.celsius=-12;d.weather.fields=255;d.weather.wind=27;d.weather.windDir=315;d.weather.feels=-130;d.weather.high=80;d.weather.low=-140;d.weather.humidity=870;d.weather.rain=1000;d.weather.uv=50;d.weather.condition="多云";d.weather.city="测试城市";d.weather.extended=true;render(P::InfoWeather,0,d,"weather");render(P::InfoWeather,1,d,"weather-detail");render(P::InfoWeather,2,d,"weather-text");d.weather.sky=0;d.weather.condition=nullptr;render(P::InfoWeather,0,d,"weather-sky-unknown");d.weather.sky=2;
 d.weather.sky=1;d.weather.celsius=-7;d.weather.stamp=1798630440;d.weather.city="天津";d.weather.condition="晴朗";d.weather.low=-100;d.weather.high=-30;d.weather.feels=-240;d.weather.rain=0;render(P::InfoWeather,0,d,"weather-short");
 d.weather.sky=3;render(P::InfoWeather,0,d,"weather-rain");
 d.weather.extended=false;d.weather.fields=0;d.weather.city=d.weather.condition=nullptr;d.weather.celsius=60;render(P::InfoWeather,0,d,"weather-fallback");
 d.count=6;d.privateEnabled=true;for(unsigned i=0;i<6;++i){auto&e=d.events[i];e.start=1798588800+i*7200;e.duration=7202;e.received=1798588700;e.title=i%2?"项目会议安排测试标题很长":"模拟日历事项";e.location="模拟测试工作室地点信息";e.notes="合成日程备注，不含任何真实个人信息";e.calendar="示例日历";}
 render(P::InfoCalendar,0,d,"calendar-a");render(P::InfoCalendar,1,d,"calendar-b");render(P::InfoCalendar,2,d,"event-details");render(P::InfoCalendar,3,d,"event-notes");for(uint8_t i=4;i<14;++i){char b[24];std::snprintf(b,sizeof b,"event-pane-%u",i);render(P::InfoCalendar,i,d,b);}
 d.location.stamp=1798588800;d.location.lat=-89000000;d.location.lon=179999999;d.location.city="这是一处虚构测试位置城市名很长";render(P::InfoLocation,0,d,"location");d.location.city="天津";render(P::InfoLocation,0,d,"location-short");
 d.events[1].start+=86400;render(P::InfoCalendar,0,d,"calendar-mixed-dates");
 puts("PASS actual information renderer: 27 frames + physical-navigation model, locked and active health safety, preserved task grid.");
}
