#include "../Zhiyu/maintenance_view.hpp"
#include <cassert>
#include <cstdio>
int main(){
  using namespace lab;
  watchy::hal::Frame frame;
  for(unsigned f=0;f<8;f++){
    DisplayPreferences p;p.round=f&1;p.gray=f&2;p.partial=f&4;
    auto r=decodeDisplay(encodeDisplay(p),true);
    assert(r.round==p.round&&r.gray==p.gray&&r.partial==p.partial);
    auto cold=decodeDisplay(encodeDisplay(p),false);assert(!cold.round&&!cold.gray&&!cold.partial);
    auto j=encodeDisplay(p);j.complement^=1;
    auto corrupt=decodeDisplay(j,true);assert(!corrupt.round&&!corrupt.gray&&!corrupt.partial);
    assert(!(p.grayActive()&&p.partialActive()));
    for(bool edit:{false,true}){
      auto rr=renderDisplayMenu(edit,p,frame);
      if(!rr.rendered)fprintf(stderr,"settings f=%u edit=%d clipped=%u missing=%u\n",f,edit,rr.clippedPixels,rr.missingStaticGlyphs);
      assert(rr.rendered);
    }
  }
  puts("settings: 8 preference combinations, retention/corruption/safety gate, 16 renders PASS");
}
