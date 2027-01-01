#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include "ui/inbox.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <initializer_list>
using namespace watchy;
void save(const hal::Frame&f,const char* name){
 const char* dir=std::getenv("WATCHY_NOTICE_PREVIEWS");if(!dir)return;
 char path[512];std::snprintf(path,sizeof path,"%s/%s.pbm",dir,name);
 auto* out=std::fopen(path,"wb");assert(out);std::fputs("P4\n200 200\n",out);
 for(int y=0;y<200;y++)for(int x=0;x<200;x+=8){
  unsigned b=0;for(int j=0;j<8;++j)if(f.ink(x+j,y))b|=0x80u>>j;
  std::fputc(int(b),out);
 }std::fclose(out);
}
int main(){
 State s{};s.nowEpochSeconds=1798559160;s.bleConnected=s.bleDesired=true;
 s.notificationCount=8;s.notificationOverflow=true;s.batteryBarsKnown=true;s.batteryBars=3;
 const char* msgs[]={"实验组: 进样结束，数据已保存","实验预约: 明日上午九点","Codex: Firmware build succeeded. All checks passed. Device validation is still pending. Please verify the screen, battery and Bluetooth connection in the next device test. This message uses a synthetic fixture.","测试消息: 会议取消","QQ: Hello","新通知: 记录已完成","GPT: task complete","微信: ok"};
 for(unsigned i=0;i<8;i++){auto& n=s.notifications[i];n.uid=i+100;n.app=NotificationApp(i%3);n.timestamp=i==1?0:s.nowEpochSeconds-i*120;std::strncpy(n.text,msgs[i],sizeof n.text-1);}
 mite::Peripherals p{};mite2::Navigator nav;nav.home(s,p);
 mite::Options o;o.showNotificationText=true;o.utcOffsetSeconds=8*3600;
 mite_stockface::Observations obs{};
 auto setTemperature=[&](uint8_t sky,int8_t temperature){
#ifdef WATCHY_WEATHER_RUNTIME
   obs.weatherSky=sky;obs.weatherC=temperature;
#else
   obs.chipTemperatureKnown=sky!=0;obs.chipTemperatureC=temperature;
#endif
 };setTemperature(1,12);
 auto render=[&](){hal::Frame f;watch_round::coverage().clear();auto r=mite_zh::render(s,false,p,nav,f,mite2::Gate::Interactive,o,mite_zh::PairingObservation::Unknown,obs);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);return f;};
 for(bool round:{false,true}){
  watch_round::enabled()=round;
  for(unsigned sky=0;sky<=3;++sky){
   setTemperature(uint8_t(sky),sky==2?-12:12);
   auto badge=render();if(sky==1)save(badge,round?"rounded-notice":"stock-notice");
   if(sky==0)save(badge,round?"rounded-notice-unknown-weather":"stock-notice-unknown-weather");
   s.notificationCount=0;auto weather=render();if(sky==1)save(weather,round?"rounded-weather":"stock-weather");
   // Every pixel outside the original icon bounds is IDENTICAL: known and
   // unknown temperature glyphs and °C do not move or disappear.
   for(int y=0;y<200;y++)for(int x=0;x<200;x++)if(y<147||y>178||x<142||x>189)assert(badge.ink(x,y)==weather.ink(x,y));
   assert(std::memcmp(badge.data,weather.data,sizeof badge.data));s.notificationCount=8;
  }
  setTemperature(1,12);
  // Four real band states and the unknown observation are distinct.
  s.notificationCount=0;
  for(unsigned bands=0;bands<=4;++bands){
   s.batteryBarsKnown=bands<4;s.batteryBars=uint8_t(bands);s.batteryKnown=false;
   auto f=render();
   for(int i=0;i<3;++i)for(int y=80;y<90;++y)for(int x=158+8*i;x<164+8*i;++x)
    if(bands<4)assert(f.ink(x,y)==(unsigned(i)<bands));
   if(bands==4){
    assert(f.ink(164,83)&&f.ink(169,83)&&f.ink(174,83)&&!f.ink(168,83)&&!f.ink(158,80));
    s.batteryKnown=true;s.batteryPct=100;auto stale=render();
    assert(!std::memcmp(f.data,stale.data,sizeof f.data));
    s.batteryKnown=false;
   }
   assert(f.ink(154,79)&&f.ink(186,79)&&f.ink(189,82));
   char name[40];std::snprintf(name,sizeof name,"%s-battery-%u",round?"rounded":"stock",bands);save(f,name);
  }
  s.batteryBarsKnown=true;s.batteryBars=3;s.notificationCount=8;

 }
 assert(nav.dispatch(Button::Back,s,p).action==mite2::Action::ShortcutNote);assert(nav.state().page==mite::Page::Notifications);
 nav.dispatch(Button::Down,s,p);nav.dispatch(Button::Down,s,p);assert(nav.state().selectedNote==2);
 auto list=render();save(list,"list");assert(nav.dispatch(Button::Menu,s,p).action==mite2::Action::Select&&nav.state().noteDetail);
 auto detail=render();save(detail,"detail-1");assert(std::memcmp(list.data,detail.data,sizeof list.data));
 assert(inbox::pages(s.notifications[2])>1);assert(nav.dispatch(Button::Down,s,p).action==mite2::Action::Next&&nav.state().notePage==1);
 save(render(),"detail-2");
 // A new/modified notification reorder does not move the selected identity.
 auto item=s.notifications[2];s.notifications[2]=s.notifications[3];s.notifications[3]=item;
 nav.reconcile(s,p);assert(nav.state().noteDetail&&nav.state().selectedNote==3);
 assert(nav.dispatch(Button::Back,s,p).action==mite2::Action::Back&&!nav.state().noteDetail&&nav.state().selectedNote==3);
 save(render(),"list-scroll");
 nav.dispatch(Button::Menu,s,p);for(unsigned i=3;i<7;i++)s.notifications[i]=s.notifications[i+1];s.notificationCount=7;nav.reconcile(s,p);assert(!nav.state().noteDetail);
 o.showNotificationText=false;save(render(),"privacy-off");
 s.bleConnected=false;nav.reconcile(s,p);save(render(),"empty");assert(!nav.state().noteDetail&&nav.state().selectedNote==0);
 assert(nav.dispatch(Button::Back,s,p).action==mite2::Action::Home&&nav.state().page==mite::Page::Home);
 // Radio appearance uses real state observations, not optimistic toggle intent.
 for(bool round:{false,true}){
  watch_round::enabled()=round;
  for(int phase=0;phase<4;++phase){
   const bool on=phase!=0,connected=phase==2;
   obs.wifi=obs.ble=phase==3?mite_stockface::RadioObservation{}:mite_stockface::RadioObservation(true,on,true,connected);s.bleConnected=connected;s.notificationCount=0;
   auto f=render();
   if(phase==0)for(int y=75;y<=93;++y){
    const int dx=93-y-9;
    assert(f.ink(114+dx,y)&&f.ink(115+dx,y));
    assert(f.ink(139+dx,y)&&f.ink(140+dx,y));
   }
   if(phase==1||phase==3){
    assert(f.ink(126,86)&&f.ink(148,86)&&f.ink(126,93)&&f.ink(148,93));
    for(int yy=86;yy<=93;yy++)for(int xx=0;xx<4;xx++)assert(f.ink(125+xx,yy)==f.ink(147+xx,yy));
   }
   char name[32];std::snprintf(name,sizeof name,"%s-radio-%s",round?"rounded":"stock",phase==0?"off":phase==1?"unconnected":phase==2?"connected":"unknown");save(f,name);
  }
 }
 // UTF-8 boundaries: each scalar preserved; no continuation-byte slicing.
 Notification utf{};std::strcpy(utf.text,"甲乙丙丁戊己庚辛壬癸甲乙丙丁");const auto k=inbox::advance(utf.text,sizeof utf.text,0,12);assert(k==36&&uint8_t(utf.text[k])>=0xc2);
 std::puts("PASS exact PR6 notice rendering/navigation: both badges retain all temperature pixels, weather restore, five battery observations, 3 rows, 8-cache scroll, detail pagination, UID reorder/delete, disconnect and UTF-8");
}
