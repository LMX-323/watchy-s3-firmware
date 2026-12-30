// Uses actual staged Mite UI and Settings renderer, not synthetic boxes.
#undef ARDUINO
#include "../Zhiyu/d67_panel.hpp"
#define ARDUINO 100
#include "../Zhiyu/settings_view.hpp"
#include "ui/mite_theme_zh/adapter.hpp"
#include <cassert>
#include <cstdio>
using namespace watchy;
using namespace lab;
static void sample(const char*label,const hal::Frame&a,const hal::Frame&b){
 const auto bound=d67DirtyWindow(a.data,b.data);assert(bound.valid);
 const auto plan=d67SparsePlan(a.data,b.data,bound);
 assert(plan.count&&plan.count<=D67WritePlan::MaxWindows);
 for(unsigned y=0;y<200;++y)for(unsigned x=0;x<25;++x)if(a.data[y*25+x]!=b.data[y*25+x]){
  bool covered=false;for(unsigned i=0;i<plan.count;++i){const auto w=plan.windows[i];
   covered|=x>=w.x0&&x<=w.x1&&y>=w.y0&&y<=w.y1;
  }assert(covered);
 }
 const auto legacy=3*bound.bytes(),sparse=2*bound.bytes()+plan.bytes();
 printf("%s bound=%zu pre=%zu windows=%u old_total=%zu sparse_total=%zu wire100=%.1fms wire400=%.1fms sparse400=%.1fms\n",
 label,bound.bytes(),plan.bytes(),plan.count,legacy,sparse,legacy*0.08,legacy*0.02,sparse*0.02);
}
int main(){
 State s{};s.nowEpochSeconds=1798559160;mite::Peripherals p{};mite2::Navigator n(false);mite::Options o{};
 n.home(s,p);n.dispatch(Button::Menu,s,p);
 auto render=[&](){hal::Frame f;auto r=mite_zh::render(s,false,p,n,f,mite2::Gate::Interactive,o);
 assert(r.rendered&&!r.clippedPixels&&!r.forbiddenCalls&&!r.missingStaticGlyphs);return f;};
 auto a=render();
 for(unsigned i=0;i<7;++i){n.dispatch(Button::Down,s,p);auto b=render();sample(i==3?"grid-pagination":"grid-focus",a,b);a=b;}
 SettingsList l;SettingsData d;d.caps.bluetooth=d.caps.wifi=d.caps.battery=true;
 auto settings=[&](){hal::Frame f;auto r=renderSettingsList(l,d,f);assert(r.rendered&&!r.clippedPixels&&!r.forbiddenCalls&&!r.missingStaticGlyphs);return f;};
 a=settings();for(unsigned i=0;i<4;++i){l.press(8,d);auto b=settings();sample(i==3?"settings-scroll":"settings-focus",a,b);a=b;}
 l.reset();a=settings();l.press(1,d);auto b=settings();sample("settings-family-enter",a,b);a=b;l.press(2,d);b=settings();sample("settings-family-back",a,b);
 puts("PASS actual grid/Settings changed-byte plans cover the frame, unchanged renderer pixels retained.");
}
