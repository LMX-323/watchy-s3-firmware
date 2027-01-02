#include "ui/mite_theme_zh/adapter.hpp"
#include "health_history.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <cmath>
using namespace watchy;
struct Ink {int lo=200,hi=-1,xlo=200,xhi=-1;};
static Ink ink(const hal::Frame&f,int xl,int xr,int yt,int yb){
 Ink b;for(int y=yt;y<=yb;++y)for(int x=xl;x<=xr;++x)if(f.ink(x,y)){
  if(y<b.lo)b.lo=y;if(y>b.hi)b.hi=y;if(x<b.xlo)b.xlo=x;if(x>b.xhi)b.xhi=x;
 }return b;
}
static void verifyHeader(const hal::Frame&f){
 const auto back=ink(f,27,58,3,24),title=ink(f,66,102,3,24),count=ink(f,106,139,3,24),up=ink(f,142,173,3,24);
 assert(back.hi>=back.lo&&title.hi>=title.lo&&count.hi>=count.lo&&up.hi>=up.lo);
 assert(std::abs(back.lo-title.lo)<=1&&std::abs(back.hi-title.hi)<=1);
 assert(std::abs((back.hi-back.lo)-(count.hi-count.lo))<=2&&std::abs(back.hi-count.hi)<=2);
 assert(back.xhi<title.xlo-2&&title.xhi<count.xlo-2&&count.xhi<up.xlo-2);
 // Previously the centered heading occupied this separate content row.
 assert(ink(f,66,139,28,43).hi==-1);
}
static void write(const hal::Frame&f,const char*p){
 std::ofstream out(p,std::ios::binary);out<<"P4\n200 200\n";out.write((const char*)f.data,sizeof f.data);assert(out.good());
}
int main(int argc,char**argv){
 State s{};s.nowEpochSeconds=1800000000;mite::Peripherals p{};mite2::Navigator n(false);
 p.health.manualStartAllowed=true;p.health.backgroundVerified=true;p.health.backgroundMinutes=15;
 n.dispatch(Button::Menu,s,p);for(unsigned i=0;i<3;++i)n.dispatch(Button::Down,s,p);n.dispatch(Button::Menu,s,p);assert(n.state().page==mite::Page::Health&&n.state().healthPage==0);
 assert(n.hints(s,p).get(Button::Menu)==mite2::Action::StartHealth);
 assert(n.dispatch(Button::Menu,s,p).intent==mite::Intent::StartPpg);
 auto draw=[&](){hal::Frame f;auto r=mite_zh::render(s,false,p,n,f,mite2::Gate::Interactive);
 if(!r.rendered)fprintf(stderr,"render page=%u clip=%u missing=%u forbidden=%u\n",n.state().healthPage,r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);
 assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);return f;};
 auto first=draw();verifyHeader(first);
 assert(ink(first,73,127,158,173).hi>=165);
 assert(ink(first,65,135,175,195).hi==-1);assert(n.dispatch(Button::Down,s,p).action==mite2::Action::HealthNext&&n.state().healthPage==1);
 assert(n.hints(s,p).get(Button::Menu)==mite2::Action::HealthBgOff);
 assert(n.dispatch(Button::Menu,s,p).intent==mite::Intent::ToggleHealthBackground);
 p.health.backgroundMinutes=0;assert(n.hints(s,p).get(Button::Menu)==mite2::Action::HealthBgOn);verifyHeader(draw());
 p.health.backgroundVerified=false;assert(n.dispatch(Button::Menu,s,p).intent==mite::Intent::None);verifyHeader(draw());
 p.health.backgroundVerified=true;p.health.backgroundMinutes=15;
 lab::healthhist::View history{};history.clockKnown=true;p.healthHistory=&history;auto empty=draw();
 for(unsigned i=0;i<96;++i){
  if(i%9==3||i%9==4||i>34&&i<43)continue;
  const int base=i<36?61:i<60?82:74;
  history.points[i]={uint8_t(base+int(5*std::sin(i*.7))+((i>61&&i<71)?20:0)),uint8_t(i%4==1||i%7==0?0:96+(i/5)%3)};
 }
 auto chart=draw();verifyHeader(chart);verifyHeader(empty);
assert(memcmp(empty.data,chart.data,sizeof chart.data));
 // No line interpolation: a long missing run has no HR/SpO2 ink in the
 // interior of either plot, where axes and labels do not extend.
 for(int x=90;x<=99;++x)for(int y=57;y<=94;++y)assert(!chart.ink(x,y));
 for(int x=90;x<=99;++x)for(int y=121;y<=154;++y)assert(!chart.ink(x,y));
 if(argc==4){write(first,argv[1]);write(chart,argv[2]);write(empty,argv[3]);}
 assert(n.dispatch(Button::Up,s,p).action==mite2::Action::HealthPrevious&&n.state().healthPage==0);
 n.dispatch(Button::Up,s,p);assert(n.state().healthPage==1);
 p.health.phase=mite::HealthPhase::Measuring;n.reconcile(s,p);assert(n.state().healthPage==0);
 assert(n.dispatch(Button::Down,s,p).intent==mite::Intent::None&&n.state().healthPage==0);
 assert(n.dispatch(Button::Menu,s,p).intent==mite::Intent::CancelPpg);
 p.health.phase=mite::HealthPhase::Fault;p.health.stopRequired=true;n.reconcile(s,p);
 assert(n.state().healthPage==0&&n.dispatch(Button::Up,s,p).intent==mite::Intent::None);
 printf("PASS real two-page Health navigation, manual guard, verified background toggle, actual isolated scatter dots/empty/fault frames\n");
}
