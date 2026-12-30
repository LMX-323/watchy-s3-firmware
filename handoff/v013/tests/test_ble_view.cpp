#include "../Zhiyu/ble_view.hpp"
#include <cassert>
#include <cstdio>
struct V{bool enabled=false,ready=false,challenge=false,fault=false;unsigned number=123456;};
int main(){
  watchy::hal::Frame frame{};
  unsigned n=0;
  for(unsigned i=0;i<64;++i){V v;v.enabled=i&1;v.ready=i&2;v.challenge=i&4;v.fault=i&8;
    auto r=lab::renderBlePage(v,i&16,i&32,frame);
    if(!r.rendered)std::fprintf(stderr,"fixture %u: clipped=%u missing=%u forbidden=%u\n",i,r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);
    assert(r.rendered);++n;
  }
  printf("BLE renderer %u bounded fixtures passed\n",n);
}
