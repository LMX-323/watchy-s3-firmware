#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <cstring>
using namespace watchy;
int main(){
 State s{};s.nowEpochSeconds=1798559160;
 mite::Peripherals p{};mite2::Navigator nav(false);mite::Options opt;opt.utcOffsetSeconds=8*3600;nav.home(s,p);
 p.health.phase=mite::HealthPhase::Result;p.health.sampleFresh=true;p.health.signal=mite::Signal::Good;
 p.health.heartRateValid=true;p.health.bpm=88;p.health.spo2Valid=true;p.health.spo2Pct=99;
 p.steps.phase=mite::StepsPhase::Result;p.steps.stepsFresh=true;p.steps.stepsValid=true;p.steps.steps=12345;
 auto render=[&](uint8_t sky,int8_t temp){
  hal::Frame f;watch_round::coverage().clear();mite_stockface::Observations obs{};
  obs.weatherSky=sky;obs.weatherC=temp;
  const auto r=mite_zh::render(s,false,p,nav,f,mite2::Gate::Interactive,opt,mite_zh::PairingObservation::Unknown,obs);
  assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls&&!watch_round::coverage().clipped);return f;
 };
 for(bool round:{false,true}){
  watch_round::enabled()=round;
  auto unknown=render(0,0),sun=render(1,-12),cloud=render(2,-12),rain=render(3,-12);
  assert(memcmp(unknown.data,sun.data,sizeof unknown.data)&&memcmp(sun.data,cloud.data,sizeof unknown.data)&&memcmp(cloud.data,rain.data,sizeof unknown.data));
  auto noSky=render(4,-12);assert(memcmp(noSky.data,unknown.data,sizeof unknown.data));
  // The same credible temperature is retained with unknown sky, but sky lane blank.
  for(int y=147;y<=178;++y)for(int x=142;x<=189;++x)assert(!noSky.ink(x,y));
  for(int y=0;y<200;++y)for(int x=0;x<200;++x)if(y<147||y>178||x<142||x>189)assert(noSky.ink(x,y)==sun.ink(x,y));
  for(int value:{-90,-12,-1,0,60}){
   const auto f=render(1,int8_t(value));
   // Weather changes must not touch time/date/status or health and step icons.
   for(int y=0;y<200;++y)for(int x=0;x<200;++x)
    if(y<100||x<100)assert(f.ink(x,y)==unknown.ink(x,y));
   assert(memcmp(f.data,unknown.data,sizeof f.data));
  }
 }
 puts("PASS actual stock/rounded face weather rendering with simultaneous health/steps; icons and digits stay in weather lane.");
}
