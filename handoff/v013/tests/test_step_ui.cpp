#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace watchy;
int main(){
 State s{};s.nowEpochSeconds=1798559160;
 mite::Peripherals p;mite2::Navigator nav(false);mite::Options o;o.utcOffsetSeconds=8*3600;
 auto render=[&](){hal::Frame f;watch_round::coverage().clear();const auto r=mite_zh::render(s,false,p,nav,f,mite2::Gate::Interactive,o);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);return f;};
 p.steps.partialOnly=true;p.steps.stepToggleAllowed=true;
 for(bool round:{false,true}){watch_round::enabled()=round;nav.home(s,p);p.steps.stepsValid=p.steps.stepsFresh=false;auto unknown=render();p.steps.stepsValid=p.steps.stepsFresh=true;p.steps.steps=123;p.steps.phase=mite::StepsPhase::Result;const auto partial=render();assert(!memcmp(unknown.data,partial.data,sizeof unknown.data));p.steps.backgroundFace=true;const auto sampled=render();unsigned diffs=0;for(int yy=0;yy<200;++yy)for(int xx=0;xx<200;++xx)if(sampled.ink(xx,yy)!=unknown.ink(xx,yy)){++diffs;assert(xx>=31&&xx<138&&yy>=150&&yy<=180);}assert(diffs);
#ifdef WATCHY_NATIVE422_DAILY
 p.steps.partialOnly=false;const auto whole=render();assert(!memcmp(sampled.data,whole.data,sizeof whole.data));p.steps.partialOnly=true;
#else
 assert(sampled.ink(32,164));
#endif
 p.steps.backgroundFace=false;}
 nav.home(s,p);nav.dispatch(Button::Menu,s,p);for(unsigned i=0;i<6;++i)nav.dispatch(Button::Down,s,p);nav.dispatch(Button::Menu,s,p);assert(nav.state().page==mite::Page::Steps);
 assert(nav.dispatch(Button::Menu,s,p).intent==mite::Intent::StartSteps);
 p.steps.stepsValid=p.steps.stepsFresh=false;const auto unknown=render();p.steps.stepsValid=p.steps.stepsFresh=true;p.steps.steps=0;const auto zero=render();assert(memcmp(unknown.data,zero.data,sizeof zero.data));p.steps.steps=123;const auto count=render();assert(memcmp(zero.data,count.data,sizeof count.data));p.steps.stepRunning=true;assert(nav.dispatch(Button::Menu,s,p).intent==mite::Intent::StopSteps);(void)render();
 printf("PASS real UI entry Steps menu/start/stop, unknown vs measured zero, actual count, both primary faces omit unmarked partial data, show explicit sampled marker\n");
}
