#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace watchy;
int main(){
 State s{};s.nowEpochSeconds=1798559160;
 mite::Peripherals p{};mite2::Navigator nav(false);mite::Options o;o.utcOffsetSeconds=8*3600;
 int renderedFrame=0;auto render=[&](){++renderedFrame;hal::Frame f;watch_round::coverage().clear();auto r=mite_zh::render(s,false,p,nav,f,mite2::Gate::Interactive,o);if(!r.rendered||r.clippedPixels||r.missingStaticGlyphs||r.forbiddenCalls)std::fprintf(stderr,"health frame %d clip=%u glyph=%u forbidden=%u\n",renderedFrame,unsigned(r.clippedPixels),unsigned(r.missingStaticGlyphs),unsigned(r.forbiddenCalls));assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);return f;};
 nav.home(s,p);nav.dispatch(Button::Menu,s,p);
 for(unsigned i=0;i<3;++i)nav.dispatch(Button::Down,s,p);
 nav.dispatch(Button::Menu,s,p);assert(nav.state().page==mite::Page::Health);
 assert(nav.dispatch(Button::Menu,s,p).intent==mite::Intent::None);
 p.health.manualStartAllowed=true;assert(nav.dispatch(Button::Menu,s,p).intent==mite::Intent::StartPpg);
 const auto empty=render();p.health.phase=mite::HealthPhase::Measuring;p.health.signal=mite::Signal::Good;p.health.progressPct=50;
 assert(nav.dispatch(Button::Back,s,p).intent==mite::Intent::CancelPpg);const auto measuring=render();assert(memcmp(empty.data,measuring.data,sizeof empty.data));
 p.health.phase=mite::HealthPhase::Result;p.health.heartRateValid=true;p.health.sampleFresh=true;p.health.bpm=75;p.health.spo2Valid=false;p.health.ratioMilli=625;
 const auto result=render();assert(memcmp(measuring.data,result.data,sizeof result.data));
 p.health.spo2Pct=98;const auto invalid=render();assert(!memcmp(result.data,invalid.data,sizeof invalid.data));
 p.health.ratioMilli=425;p.health.spo2ReferencePct=96;const auto unknown=render();
 p.health.oxygenReference=mite::OxygenReference::FingerComparison;const auto finger=render();
 assert(memcmp(unknown.data,finger.data,sizeof finger.data));
 p.health.oxygenReference=mite::OxygenReference::WristUncalibrated;const auto wrist=render();
 assert(!memcmp(wrist.data,finger.data,sizeof wrist.data)); // same concise reference label
 p.health.cachedResult=true;const auto cachedWrist=render();
 assert(memcmp(cachedWrist.data,wrist.data,sizeof wrist.data));
 p.health.ratioMilli=445;const auto out=render();p.health.spo2ReferencePct=0;const auto unob=render();
 assert(!memcmp(out.data,unob.data,sizeof out.data));
 p.health.cachedResult=false;p.health.oxygenReference=mite::OxygenReference::None;
 p.health.ratioMilli=0;const auto noRatio=render();assert(memcmp(result.data,noRatio.data,sizeof result.data));
 p.health.phase=mite::HealthPhase::Fault;p.health.signal=mite::Signal::Poor;p.health.stopRequired=true;const auto fault=render();assert(memcmp(fault.data,result.data,sizeof fault.data));
 // The stock/rounded face's existing HR/oxygen row displays a plain numeric
 // reference; leaving the domain or expiry removes it. No new slot/face.
 p.health={};p.health.phase=mite::HealthPhase::Result;p.health.heartRateValid=true;
 p.health.sampleFresh=true;p.health.signal=mite::Signal::Good;p.health.bpm=200;
 p.health.ratioMilli=425;p.health.spo2ReferencePct=96;p.health.cachedResult=true;
 nav.home(s,p);
 const bool modes[]={false,true};for(bool rounded:modes){
   watch_round::enabled()=rounded;
   p.health.oxygenReference=mite::OxygenReference::None;const auto blank=render();
   p.health.oxygenReference=mite::OxygenReference::WristUncalibrated;const auto reference=render();
   assert(memcmp(blank.data,reference.data,sizeof reference.data));
   // The reference uses exactly the existing numeric rendering, but never
   // sets clinical validity; compare with a UI-only valid fixture.
   assert(!p.health.spo2Valid);p.health.spo2Valid=true;p.health.spo2Pct=96;
   const auto sameDigits=render();assert(!memcmp(reference.data,sameDigits.data,sizeof reference.data));
   p.health.spo2Valid=false;p.health.spo2Pct=0;
   p.health.spo2ReferencePct=99;const auto wrong=render();assert(!memcmp(blank.data,wrong.data,sizeof blank.data));
   p.health.spo2ReferencePct=96;
 }
 puts("PASS actual Health UI and stock/rounded face: manual start/cancel, bounded labeled reference, invalid SpO2 hidden, stop-unverified screen");
}
