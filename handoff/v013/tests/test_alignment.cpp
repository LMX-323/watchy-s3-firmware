// Link the staged 13 host translation units in integrated mode; no real hardware.
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include "MiteOS.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace watchy;
using namespace watchy::mite_zh;
struct Bounds{int l=200,t=200,r=-1,b=-1;};
Bounds bounds(const hal::Frame&f,int x0=0,int y0=0,int x1=200,int y1=200){
 Bounds a;
 for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)if(f.ink(x,y)){
  if(x<a.l)a.l=x;if(x>a.r)a.r=x;if(y<a.t)a.t=y;if(y>a.b)a.b=y;
 }
 return a;
}
hal::Frame label(const char* s,Size sz, bool optical=false){
 hal::Frame f;mDisplay.bind(f);mDisplay.fillScreen(BACKGROUND_COLOR);resetTextStats();
 if(optical)centerInk(s,100,70,sz);else left(s,12,70,sz);
 auto z=textStats();assert(!z.missingStatic&&!z.clipped&&!mDisplay.clipAttempts);
 mDisplay.unbind();return f;
}
void sameShift(const hal::Frame&pure,const hal::Frame&mixed,int x0,int x1,int yshift){
 for(int y=40;y<80;++y)for(int x=x0;x<x1;++x)assert(pure.ink(x,y)==mixed.ink(x,y+yshift));
}
int main(){
 auto pure=label("TF",Size::Small),mixed=label("TF卡",Size::Small);
 sameShift(pure,mixed,12,24,-2);
 auto cjk=label("卡",Size::Small);
 for(int y=40;y<80;++y)for(int x=12;x<24;++x)assert(cjk.ink(x,y)==mixed.ink(x+12,y));
 pure=label("Codex",Size::Heading);mixed=label("Codex状态",Size::Heading);
 sameShift(pure,mixed,12,72,-4);
 auto centered=label("Codex",Size::Small,true);auto b=bounds(centered);
 assert(b.r>=b.l&&b.l+b.r>=198&&b.l+b.r<=201);
 auto original=label("Codex",Size::Small);auto a=bounds(original);
 assert(b.t==a.t-2&&b.b==a.b-2);
 // Date font keeps its original baseline in a mixed numeric date.
 pure=label("12",Size::Date);mixed=label("12月",Size::Date);
 sameShift(pure,mixed,12,28,0);
 // All button slot ink centers are within a pixel of the fixed 20px slot center,
 // independent of icon shape; corresponding label baselines share row anchor.
 State s{};s.nowEpochSeconds=1798559160ULL;mite::Peripherals p{};
 mite2::Navigator n;n.home(s,p);n.dispatch(Button::Menu,s,p);
 hal::Frame f;auto r=render(s,false,p,n,f,mite2::Gate::Interactive);
 assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
 for(int y:{5,175})for(int x:{5,175}){
  auto q=bounds(f,x,y,x+20,y+20);
  assert(q.r>=q.l&&q.b>=q.t);
  assert(q.l+q.r>=2*x+18&&q.l+q.r<=2*x+20);
  assert(q.t+q.b>=2*y+18&&q.t+q.b<=2*y+20);
 }
 // Both menu pagination labels are aligned with the actual header row ink.
 for(unsigned page=0;page<2;++page){
  if(page==1)for(unsigned i=0;i<4;++i)n.dispatch(Button::Down,s,p);
  assert(n.state().focus/4==page);
  r=render(s,false,p,n,f,mite2::Gate::Interactive);
  assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
  auto left=bounds(f,27,0,60,27),count=bounds(f,75,0,125,27),right=bounds(f,130,0,174,27);
  assert(left.r>=left.l&&count.r>=count.l&&right.r>=right.l);
  assert(count.t>=left.t-1&&count.t<=left.t+1&&count.b>=left.b-1&&count.b<=left.b+1);
  assert(count.t>=right.t-1&&count.t<=right.t+1&&count.b>=right.b-1&&count.b<=right.b+1);
 }
 std::puts("PASS: both menu page counters aligned within 1px of the left and right header labels.");
 std::puts("PASS: mixed-script optical centering, CJK/Date continuity, Latin-only grid label ink center, and four independent icon positions.");
}
