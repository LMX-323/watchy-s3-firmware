#include "health_coexist.hpp"
#include "battery_runtime.hpp"
#include <cassert>
#include <cstdio>
unsigned pinReads=0,adcReads=0,pinModes=0,adcConfigs=0,mockAdc=3134,mockRawAdc=4095,rawAdcReads=0;
int mockCharge=1;
MockSerial Serial;
using namespace lab::healthgate;
using namespace lab::battery;
constexpr uint64_t E=1798559160;
int main(){
 // Stop/fault, link authorization and generation are independent of inbox load.
 assert(bleAllowed(false,false,false,false,false,false,false,false,false,false,false,false,false,0,0));
 assert(bleAllowed(true,false,true,true,false,true,true,false,false,false,true,true,false,1,0));
 assert(!bleAllowed(true,false,true,true,false,true,true,false,false,false,true,false,false,1,0));
 assert(bleAllowed(true,false,true,true,false,true,true,false,false,false,true,false,true,1,1));
 assert(!bleAllowed(true,false,true,true,false,true,true,false,false,false,true,true,true,2,1));
 assert(!bleAllowed(true,false,true,true,true,true,true,false,false,false,true,true,true,1,1));
 assert(!bleAllowed(true,false,true,true,false,true,true,false,false,false,false,true,true,1,1));
 assert(!bleAllowed(true,false,true,true,false,true,true,true,false,false,true,true,true,1,1));
 assert(!bleAllowed(true,false,true,true,false,true,false,false,false,false,true,true,true,1,1));
 assert(!bleAllowed(true,true,true,true,false,true,true,false,false,false,true,true,true,1,1));
 assert(!bleAllowed(true,false,true,true,false,true,true,false,false,true,true,true,true,1,1));
 assert(!bleAllowed(false,false,false,false,false,false,false,false,false,false,false,false,true,0,1));
 Observation o{}; assert(!backgroundPower(o)); assert(manualPower(false,0,false,0,false));
 assert(!manualPower(true,0,true,100,false)&&!manualPower(false,0,true,19,false));
 Runtime connected;assert(!backgroundPower(connected.freshPower(E,false)));
 assert(connected.poll(0,E,[]{return true;},o));
 assert(o.pctSaturated&&o.pct==100&&!o.known&&backgroundPower(o));
 assert(backgroundPower(connected.freshPower(E+60,false)));
 assert(!backgroundPower(connected.freshPower(E+61,false))&&!backgroundPower(connected.freshPower(E+1,true)));
 auto j=connected.journal(); Runtime deep,warm;
 assert(backgroundPower(deep.restore(j,true,true,E+40,false))&&backgroundPower(deep.freshPower(E+40,false)));
 assert(!backgroundPower(warm.restore(j,true,false,E+40,false))&&!backgroundPower(warm.freshPower(E+40,false)));
 deep.invalidateCache();assert(!backgroundPower(deep.freshPower(E+40,false)));
 mockAdc=2909;assert(connected.poll(60000,E+60,[]{return true;},o)&&o.pct==20&&backgroundPower(o));
 mockAdc=2904;assert(connected.poll(120000,E+120,[]{return true;},o)&&o.pct<20&&!backgroundPower(o));
 o.known=true;o.bars=0;o.pctKnown=true;o.pct=100;assert(!backgroundPower(o));
 puts("PASS daily health coexistence: trusted idle start, ordinary ANCS work continuation, loss/reconnect/stop denied; fresh stable saturation, 20% reserve, invalid/USB/warm/stale rejected");
}
