#include "../timing_view.hpp"
#include <cassert>
#include <cstdio>
using namespace timing;
static void check(const Runtime& r,bool alert,bool valid){
 watchy::hal::Frame f;
 const auto z=lab::renderTiming(r,alert,valid,f);
 if(!z.rendered)std::printf("render failed page=%u clip=%u missing=%u forbidden=%u\n",unsigned(r.page()),z.clippedPixels,z.missingStaticGlyphs,z.forbiddenCalls);
 assert(z.rendered&&z.clippedPixels==0&&z.missingStaticGlyphs==0&&z.forbiddenCalls==0);
}
int main(){
 constexpr uint64_t E=1767225600;Runtime r;r.restore(Journal{},false,E,0);check(r,false,true);
 r.press(1,E,28800);check(r,false,true);r.press(1,E,28800);check(r,false,true);r.tick(E+300,300000);assert(r.event()==Event::Countdown);check(r,true,true);
 r.acknowledge();r.press(2,E,28800);r.press(8,E,28800);r.press(1,E,28800);check(r,false,true);r.press(1,E,28800);check(r,false,true);
 r.press(2,E,28800);r.press(8,E,28800);r.press(1,E,28800);check(r,false,false);check(r,false,true);r.press(1,E,28800);check(r,false,true);
 std::puts("Timing actual renderer full paths OK");
}
