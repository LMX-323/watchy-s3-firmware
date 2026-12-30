// Link with all 13 staged sketch units, including the generated home.cpp.
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

using namespace watchy;

static hal::Frame render(uint64_t utc) {
  auto &c=watch_round::coverage();
  c.clear();
  State s{};
  s.nowEpochSeconds=utc;
  mite::Peripherals peripherals{};
  mite2::Navigator nav;
  nav.home(s,peripherals);
  mite::Options options;
  options.utcOffsetSeconds=8*3600;
  hal::Frame frame;
  auto r=mite_zh::render(s,false,peripherals,nav,frame,mite2::Gate::Interactive,options);
  assert(r.rendered && !c.clipped && !r.clippedPixels && !r.missingStaticGlyphs);
  assert(!r.forbiddenCalls && !r.fallbackDynamicGlyphs);
  assert(r.stockFaceUnavailable==(utc==0));
  return frame;
}

int main(int argc, char **argv) {
  watch_round::enabled()=true;
  constexpr uint64_t sample=1798559160; // 2026-12-29 23:46 UTC+8
  auto f=render(sample);
  auto &c=watch_round::coverage();
  static_assert(sizeof f.data==5000 && sizeof c.edges==5000,"D67 frame size");
  unsigned count[4]={};
  for (unsigned i=0;i<5000;++i) for(unsigned bit=1;bit<256;bit<<=1) {
    unsigned high=(f.data[i]&bit)!=0, low=((f.data[i]^c.edges[i])&bit)!=0;
    ++count[high*2+low];
  }
  for(auto n:count) assert(n>0);
  if (argc==2) {
    FILE *out=fopen(argv[1],"wb");
    assert(out && fwrite(f.data,1,5000,out)==5000 && fwrite(c.edges,1,5000,out)==5000);
    assert(!fclose(out));
  }
  render(0);
  for(unsigned i=0;i<25*68;++i) assert(!c.edges[i]);
  std::set<std::string> times, dates;
  for(unsigned i=0;i<1440;++i) {
    f=render(sample-(23*60+46)*60+i*60);
    assert(times.emplace(reinterpret_cast<const char*>(f.data),25*68).second);
  }
  for(unsigned i=0;i<366;++i) {
    f=render(1704067200ULL+i*86400);
    std::string date;
    for(int y=74;y<96;++y) for(int x=10;x<94;++x)
      date.push_back(f.ink(x,y)?'#':'.');
    assert(dates.insert(date).second);
  }
  printf("PASS 1440 times, 366 dates, unset time. White/light/dark/black %u/%u/%u/%u\n",
         count[0],count[1],count[2],count[3]);
}
