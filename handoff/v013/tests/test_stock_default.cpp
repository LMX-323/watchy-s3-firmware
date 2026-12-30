#include "ui/mite_theme_zh/adapter.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#ifdef WATCHY_DISPLAY_SETTINGS
#include "ui/mite_theme_stockface/coverage.hpp"
#endif
int main(){
  using namespace watchy;
  mite::Peripherals p{};
  mite2::Navigator nav;
  State s{};
  nav.home(s,p);
  mite::Options options;options.utcOffsetSeconds=8*3600;
  hal::Frame frame;
#ifdef WATCHY_DISPLAY_SETTINGS
  assert(!watch_round::enabled());
#endif
  for(auto e:{0ULL,1798559160ULL,1798559220ULL,1704067200ULL,1798559580ULL}){
    s.nowEpochSeconds=e;
    auto r=mite_zh::render(s,false,p,nav,frame,mite2::Gate::Interactive,options);
    assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
    fwrite(frame.data,1,5000,stdout);
  }
}
