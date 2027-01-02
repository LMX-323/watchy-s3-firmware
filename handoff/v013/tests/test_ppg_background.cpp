#include "ppg_background.hpp"
#include <cassert>
#include <iostream>
using namespace lab::ppgbg;
constexpr uint64_t E=1800000000;
void optIn(){
 Schedule s;s.restore({},false,E);
 assert(!s.interval()&&!s.verified()&&!s.due(E+3600));
 assert(!s.configure(15,E));
 assert(!s.verifyManual(E,0,650,true)&&!s.verifyManual(E,75,650,false));
 assert(s.verifyManual(E,75,650,true)&&s.configure(15,E));
 assert(!s.due(E+899)&&s.due(E+900)&&s.claim(E+900));
 assert(!s.claim(E+901)&&!s.due(E+1799)&&s.due(E+1800));
}
void skipAndRestore(){
 Schedule s;s.restore({},false,E);assert(s.verifyManual(E,75,650,true));assert(s.configure(5,E));
 // Claim before radio/battery/physical busy check; failed slot consumed.
 assert(s.claim(E+300));
 auto j=s.journal();Schedule deep;deep.restore(j,true,E+360);
 assert(deep.interval()==5&&deep.verified()&&!deep.due(E+599)&&deep.due(E+600));
 assert(deep.claim(E+1200));assert(!deep.due(E+1201)); // no catch-up
 Schedule cold;cold.restore(j,false,E+360);assert(!cold.interval()&&!cold.verified());
 j.checksum^=1;deep.restore(j,true,E+360);assert(!deep.interval());
}
void cache(){
 Schedule s;s.restore({},false,E);assert(s.verifyManual(E,75,650,true));assert(s.configure(10,E));
 assert(s.claim(E+600));assert(!s.accept(E+610,75,650,false));assert(!s.latest(E+610).valid);
 assert(s.accept(E+612,75,650,true));assert(s.latest(E+612).valid);
 auto j=s.journal();Schedule deep;deep.restore(j,true,E+660);
 auto sample=deep.latest(E+672);assert(sample.valid&&sample.bpm==75&&sample.ageMinutes==1&&sample.ratio==650);
 assert(deep.claim(E+1200));assert(deep.latest(E+1800).valid); // failed later window does not erase last good
 assert(!deep.latest(E+1812).valid&&deep.expire(E+1812));
 assert(deep.journal().bpm==0&&!deep.journal().ratio);
 assert(deep.configure(0,E+1820)&&!deep.interval()&&deep.verified()&&!deep.latest(E+1820).valid);
}
void optionalReference(){
 Schedule s;s.restore({},false,E);assert(s.verifyManual(E,73,428,true)&&s.configure(15,E));
 assert(s.claim(E+900)&&s.accept(E+912,80,420,true));
 assert(s.latest(E+912).ratio==420);
 // A fresh HR-only fuzzy result replaces the previous optical R; no stale reference.
 assert(s.claim(E+1800)&&s.accept(E+1812,75,0,true));
 assert(s.latest(E+1812).valid&&!s.latest(E+1812).ratio);
 assert(!s.accept(E+1813,73,430,true)&&!s.accept(E+1813,75,10,true));
 Schedule deep;deep.restore(s.journal(),true,E+1860);assert(deep.latest(E+1860).valid&&!deep.latest(E+1860).ratio);
 auto old=s.journal();old.magic=0x50424732u;old.checksum=checksum(old);
 deep.restore(old,true,E+1860);assert(!deep.interval()&&!deep.latest(E+1860).valid);
}
void clockFault(){
 Schedule s;s.restore({},false,E);assert(s.verifyManual(E,75,650,true));assert(s.configure(15,E));
 assert(s.claim(E+900));assert(s.accept(E+912,75,650,true));
 assert(!s.observeClock(E+911)&&!s.interval()&&!s.verified()&&!s.latest(E+913).valid);
 assert(!s.configure(15,E+913));
}
void unknownBattery(){
 Schedule s;s.restore({},false,E);assert(!s.setAllowUnknownBattery(true));
 assert(s.verifyManual(E,75,650,true)&&s.configure(5,E));assert(!s.setAllowUnknownBattery(true));
 assert(!s.batteryAllowed(false,false,0)&&!s.batteryAllowed(false,true,0)&&s.batteryAllowed(false,true,1));
 assert(s.configure(15,E)&&s.setAllowUnknownBattery(true)&&s.batteryAllowed(false,false,0));
 assert(!s.batteryAllowed(true,false,0)&&!s.batteryAllowed(false,true,0));
 Schedule deep;deep.restore(s.journal(),true,E+60);assert(deep.allowUnknownBattery()&&deep.batteryAllowed(false,false,0));
 assert(deep.configure(10,E+60)&&!deep.allowUnknownBattery());
 assert(deep.configure(30,E+60)&&!deep.allowUnknownBattery()); // no implicit re-enable
}
void choices(){
 for(auto n:{0,5,10,15,30})assert(intervalValid(uint8_t(n)));
 assert(!intervalValid(1)&&!intervalValid(255));
 uint8_t x=0;for(unsigned i=0;i<5;i++)x=nextInterval(x,true);assert(x==0);
 x=0;for(unsigned i=0;i<5;i++)x=nextInterval(x,false);assert(x==0);
}
int main(){optIn();skipAndRestore();cache();optionalReference();clockFault();unknownBattery();choices();std::cout<<"PPG background: 7 groups PASS (manual gate, no catch-up, deep RTC, freshness, off/corruption/clock)\n";}
