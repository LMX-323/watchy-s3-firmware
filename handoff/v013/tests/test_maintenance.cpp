#include "../Zhiyu/maintenance_view.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
  unsigned count=0; watchy::hal::Frame frame; 
  for(int b=0;b<32;b++) for(auto source:{"none","explicit","rtc-warm","rtc-deep"}) for(auto wake:{"reset","timer","keys"}){
    lab::MaintenanceView v; v.usb=b&1;v.valid=b&2;v.prefKnown=b&4;v.pref=b&8;v.held=b&16;v.source=source;v.wake=wake;
    auto r=lab::renderMaintenance(v,frame);
    if(!r.rendered) fprintf(stderr,"bits=%d source=%s wake=%s clipped=%d missing=%d forbidden=%d\n",b,source,wake,r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);
    assert(r.rendered && !r.clippedPixels && !r.missingStaticGlyphs && !r.forbiddenCalls);
    ++count;
  }
  printf("maintenance: %u render combinations PASS\n",count);
}
