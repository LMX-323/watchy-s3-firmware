#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/watch_original.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include "../Zhiyu/display_preferences.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
using namespace watchy;
static void save(const hal::Frame& f,const char* path){
 auto* out=std::fopen(path,"wb");assert(out);std::fputs("P4\n200 200\n",out);
 for(int y=0;y<200;++y)for(int x=0;x<200;x+=8){unsigned b=0;for(int j=0;j<8;++j)if(f.ink(x+j,y))b|=0x80u>>j;std::fputc(int(b),out);}std::fclose(out);
}
int main(int argc,char**argv){
 using namespace lab;
 for(unsigned f=0;f<8;++f){
  auto p=decodeDisplay({0x57445031u,f,~f},true);
  assert(p.round==bool(f&1)&&p.gray==bool(f&2)&&p.partial==bool(f&4)&&!p.original);
 }
 DisplayPreferences p{};p.gray=true;p.partial=true;
 p.cycleFace();assert(p.round&&!p.original&&p.grayActive()&&!p.partialActive());
 p.cycleFace();assert(!p.round&&p.original&&!p.grayActive()&&p.partialActive());
 auto retained=decodeDisplay(encodeDisplay(p),true);assert(retained.original&&!retained.round&&retained.gray&&retained.partial);
 assert(!decodeDisplay(encodeDisplay(p),false).original);p.cycleFace();assert(!p.round&&!p.original&&p.merchant==1);for(unsigned i=1;i<=MerchantFaceCount;++i){assert(p.merchant==i);assert(decodeDisplay(encodeDisplay(p),true).merchant==i);assert(!decodeDisplay(encodeDisplay(p),false).merchant);assert(!p.grayActive()&&p.partialActive());p.cycleFace();}assert(!p.merchant&&!p.round&&!p.original);
 assert(!decodeDisplay({0x57445031u,9,~9u},true).round&&!decodeDisplay({0x57445031u,9,~9u},true).original);
 State s{};s.nowEpochSeconds=1798559160;s.batteryBarsKnown=true;s.batteryBars=3;
 mite::Peripherals pp{};mite2::Navigator n;mite::Options options;options.utcOffsetSeconds=8*3600;n.home(s,pp);
 mite_stockface::Observations obs{};
 obs.wifi={true,true,true,true};obs.ble={true,false,true,false};obs.weatherSky=1;obs.weatherC=-7;
 pp.steps.phase=mite::StepsPhase::Result;pp.steps.stepsValid=pp.steps.stepsFresh=true;pp.steps.steps=12345;
 auto draw=[&](){
  hal::Frame f;watch_round::coverage().clear();auto z=mite_zh::render(s,false,pp,n,f,mite2::Gate::Interactive,options,mite_zh::PairingObservation::Unknown,obs);
  if(!z.rendered)std::fprintf(stderr,"render fail clip=%u missing=%u forbidden=%u\n",z.clippedPixels,z.missingStaticGlyphs,z.forbiddenCalls);
  assert(z.rendered&&z.clippedPixels==0&&z.missingStaticGlyphs==0&&z.forbiddenCalls==0&&!watch_round::coverage().clipped);
  return f;
 };
 watch_original::enabled()=false;watch_round::enabled()=false;auto stock=draw();assert(!stock.ink(0,0));
 watch_round::enabled()=true;auto round=draw();assert(!round.ink(0,0));watch_round::enabled()=false;
 watch_original::enabled()=true;auto original=draw();assert(original.ink(0,0)&&original.ink(199,199)&&original.ink(4,4));
 auto darkcount=0u;for(int y=0;y<200;y++)for(int x=0;x<200;x++)darkcount+=original.ink(x,y);assert(darkcount>23000&&darkcount<39000);
 if(argc>=2)save(original,argv[1]);
 for(unsigned i=0;i<1440;i++){s.nowEpochSeconds=1798559160ULL+uint64_t(i)*60;draw();}
 for(unsigned i=0;i<366;i++){s.nowEpochSeconds=1798559160ULL+uint64_t(i)*86400;draw();}
 s.nowEpochSeconds=1798559160;
 // Notification changes only the weather-icon lane. Temperature remains byte-identical.
 s.bleConnected=s.bleDesired=true;obs.ble={true,true,true,true};auto clear=draw();
 s.notificationCount=1;s.notifications[0].uid=42;auto note=draw();assert(std::memcmp(clear.data,note.data,sizeof clear.data));
 for(int y=0;y<200;y++)for(int x=0;x<200;x++)if(x<145||y<151||x>193||y>189)assert(clear.ink(x,y)==note.ink(x,y));
 s.notificationCount=0;
 // Five distinct battery observations; empty not confused with unknown or stale percentage.
 hal::Frame bars[5];for(unsigned i=0;i<5;++i){s.batteryBarsKnown=i<4;s.batteryBars=uint8_t(i);bars[i]=draw();
  for(int j=0;j<3;++j)if(i<4)assert(bars[i].ink(164+j*9,79)==(unsigned(j)>=i));
  if(i)assert(std::memcmp(bars[i-1].data,bars[i].data,sizeof bars[i].data));
 }
 s.batteryKnown=true;s.batteryPct=100;auto stale=draw();assert(!memcmp(stale.data,bars[4].data,sizeof stale.data));s.batteryKnown=false;
 for(auto w:{0,1,2,3,4})for(auto t:{-90,-12,0,60,127}){obs.weatherSky=uint8_t(w);obs.weatherC=int8_t(t);draw();}
 for(auto count:{0u,1u,123456u,4294967295u}){pp.steps.steps=count;draw();}
 pp.steps.partialOnly=true;pp.steps.backgroundFace=false;auto invalid=draw();pp.steps.stepsValid=false;auto missing=draw();assert(!memcmp(invalid.data,missing.data,sizeof invalid.data));
 pp.steps.stepsValid=true;pp.steps.backgroundFace=true;draw();
 for(auto status:{0,1,2,3}){obs.wifi={status>0,status>1,status>0,status>2};obs.ble=obs.wifi;s.bleConnected=status>2;draw();}
 s.nowEpochSeconds=0;draw();s.nowEpochSeconds=1798559160;
 // Active health projection must remain normal background, and grid is not inverted.
 n.dispatch(Button::Menu,s,pp);auto grid=draw();assert(!grid.ink(0,0));n.home(s,pp);
 pp.health.phase=mite::HealthPhase::Measuring;n.reconcile(s,pp);auto health=draw();assert(!health.ink(0,0));pp.health.phase=mite::HealthPhase::Off;n.home(s,pp);
 watch_original::enabled()=false;watch_round::enabled()=false;draw();
 // Merchant face switches, RTC selection and actual render edge cases.
 for(unsigned i=1;i<=MerchantFaceCount;++i){
  watch_original::merchant()=uint8_t(i);
  fprintf(stderr,"merchant face %u\n",i);
  assert(merchantFaceCommand((std::string("FACE ")+([](unsigned n){static const char* c[]={"","BASIC","DOS","MACPAINT","POKEMON","MARIO","TETRIS","STARRY","LIGHT"};return c[n];})(i)).c_str())==i);
  s.nowEpochSeconds=1798559160;obs.weatherSky=1;obs.weatherC=-7;
  s.batteryBarsKnown=true;s.batteryBars=3;
  pp.steps.stepsValid=pp.steps.stepsFresh=true;pp.steps.steps=12345;pp.steps.backgroundFace=true;
  auto f=draw();
  if(argc>=3){char path[1024];snprintf(path,sizeof path,"%s/face%u.pbm",argv[2],i);save(f,path);}
  for(unsigned m=0;m<1440;++m){s.nowEpochSeconds=1798559160ULL+uint64_t(m)*60;draw();}
  for(unsigned d=0;d<366;++d){s.nowEpochSeconds=1798559160ULL+uint64_t(d)*86400;draw();}
  for(auto t:{-90,-12,0,60,127}){obs.weatherC=t;draw();}
  for(auto steps:{0u,1u,123456u,4294967295u}){pp.steps.steps=steps;draw();}
  s.batteryBarsKnown=false;s.nowEpochSeconds=0;pp.steps.stepsValid=false;draw();
  s.nowEpochSeconds=1798559160;pp.steps.stepsValid=true;
  n.dispatch(Button::Menu,s,pp);auto app=draw();assert(!app.ink(0,0));n.home(s,pp);
  DisplayPreferences q;q.selectMerchant(i);for(unsigned bits=0;bits<4;++bits){q.gray=bits&1;q.partial=bits&2;auto rr=decodeDisplay(encodeDisplay(q),true);assert(rr.merchant==i&&rr.gray==q.gray&&rr.partial==q.partial&&!rr.grayActive());}
 }
 watch_original::merchant()=0;
 assert(!decodeDisplay({0x57445031u,0x91,~0x91u},true).merchant);
 assert(!decodeDisplay({0x57445031u,0x19,~0x19u},true).merchant);
 assert(!merchantFaceCommand("FACE UNSUPPORTED"));
 draw();
 std::puts("PASS original dark face / RTC preference / notification temp / unknown data / projection / clipping");
}
