#include "health_history.hpp"
#include <cassert>
#include <cstdio>
using namespace lab::healthhist;
static unsigned points(const View&v){unsigned count=0;for(auto p:v.points)count+=p.hr!=0;return count;}
int main(){
 const uint32_t t=1800000000u/900u*900u;
 History h;h.restore(Journal{},false,t);assert(h.view().clockKnown&&!points(h.view()));
 assert(!h.accept(t,t,5,75,96,true));assert(!h.accept(t,t,15,75,96,false));
 assert(h.accept(t,t,15,75,96,true));assert(h.view().points[95].hr==75&&h.view().points[95].oxygen==96);
 assert(!h.accept(t+60,t,15,80,97,true));assert(!h.accept(t+61,t+61,15,80,97,true)); // same quarter
 assert(h.observe(t+1800));assert(h.view().points[93].hr==75&&!h.view().points[94].hr&&!h.view().points[95].hr);
 assert(h.accept(t+1800,t+1800,15,85,0,true));assert(h.view().points[95].hr==85&&!h.view().points[95].oxygen);
 assert(!h.accept(t+2700,t+2700,15,0,99,true));assert(!h.view().points[95].oxygen);
 assert(h.accept(t+2700,t+2700,15,90,110,true)); // invalid oxygen suppressed independently
 assert(h.view().points[95].hr==90&&!h.view().points[95].oxygen);
 auto j=h.journal();History restored;restored.restore(j,true,t+2700);assert(sameView(h.view(),restored.view()));
 restored.restore(j,false,t+2700);assert(!points(restored.view()));
 j.ring[0].hr^=1;restored.restore(j,true,t+2700);assert(!points(restored.view()));
 j=h.journal();j.ring[0]={0,99};j.crc=checksum(j);restored.restore(j,true,t+2700);assert(!points(restored.view()));
 h.observe(t+Slots*Period);assert(points(h.view())==2); // initial point expired, later points still in range
 h.observe(t+(Slots+3)*Period);assert(!points(h.view())); // all older than day
 h.accept(t+(Slots+3)*Period,t+(Slots+3)*Period,15,65,97,true);assert(points(h.view())==1);
 h.observe(t);assert(!points(h.view())); // backwards reset
 assert(h.accept(t,t,15,70,96,true));h.invalidate(t+1800);
 assert(!h.accept(t+1800,t,15,70,96,true)); // stale prior clock-domain cache rejected
 assert(!h.observe(0)&&!h.view().clockKnown&&!points(h.view()));
 History full;full.restore(Journal{},false,t);
 for(unsigned i=0;i<Slots;++i)assert(full.accept(t+i*Period,t+i*Period,15,35+i%160,70+i%31,true));
 assert(points(full.view())==96);
 assert(full.accept(t+Slots*Period,t+Slots*Period,15,75,97,true));assert(points(full.view())==96&&full.view().points[0].hr==36&&full.view().points[95].hr==75);
 const auto f=full.journal();restored.restore(f,true,t+Slots*Period+60);assert(sameView(restored.view(),full.view()));
 restored.restore(f,true,t+2*Slots*Period);assert(!points(restored.view()));
 printf("PASS 96 quarter slots, no duplicate/catchup/manual/failure, independent oxygen, expired/gap/backward/invalid clock, CRC/deep restore; journal=%zu view=%zu\n",sizeof(Journal),sizeof(View));
}
