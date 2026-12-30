#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace watchy;
int main(){
 State s{};s.nowEpochSeconds=1798559160;
 mite::Peripherals p{};mite2::Navigator nav(false);mite::Options o;o.utcOffsetSeconds=8*3600;
 auto render=[&](){hal::Frame f;watch_round::coverage().clear();auto r=mite_zh::render(s,false,p,nav,f,mite2::Gate::Interactive,o);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);return f;};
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
 p.health.ratioMilli=0;const auto noRatio=render();assert(memcmp(result.data,noRatio.data,sizeof result.data));
 p.health.phase=mite::HealthPhase::Fault;p.health.signal=mite::Signal::Poor;p.health.stopRequired=true;const auto fault=render();assert(memcmp(fault.data,result.data,sizeof fault.data));
 puts("PASS actual Health UI entry, manual start/cancel, result ratio, invalid SpO2 hidden, stop-unverified screen");
}
