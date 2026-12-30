#include "../Zhiyu/battery_runtime.hpp"
#include <cassert>
#include <cstdio>
unsigned pinReads=0,adcReads=0,pinModes=0,adcConfigs=0;
int mockCharge=1;
MockSerial Serial;
using namespace lab::battery;
int main(){
 constexpr uint64_t t=1798559160;
 Runtime r;Observation o;
 assert(!r.active()&&!r.poll(0,t,false,o)&&adcReads==0&&pinReads==0&&pinModes==0);
#ifdef WATCHY_TEST_CALIBRATED
 assert(r.start()&&r.active()&&adcReads==0);
 assert(r.poll(0,t,false,o)&&o.known&&o.pct==50&&adcReads==Samples);
 auto j=r.journal();assert(!r.poll(59999,t+59,false,o));
 Runtime deep;
 auto cache=deep.restore(j,true,true,t+59,false);
 assert(deep.active()&&cache.known&&cache.pct==50&&!cache.chargeKnown&&adcReads==Samples);
 assert(!deep.poll(0,t+59,false,o)&&adcReads==Samples);
 assert(deep.poll(1000,t+60,false,o)&&adcReads==2*Samples&&o.known);
 Runtime warm;assert(!warm.restore(j,true,false,t+59,false).known&&warm.active());
 Runtime cold;assert(!cold.restore(j,false,false,t+59,false).known&&!cold.active()&&!cold.poll(0,t,false,o));
 Runtime usb;assert(!usb.restore(j,true,true,t+59,true).known&&usb.active()&&usb.journal().flags==1);
 Runtime reversed;assert(!reversed.restore(j,true,true,t-1,false).known&&!reversed.active());
 deep.stop();assert(!deep.active()&&deep.journal().magic==0&&!deep.poll(61000,t+121,false,o));
#else
 assert(!r.start()&&!r.active()&&adcReads==0);
 assert(!r.restore(Journal{},true,true,t,false).known&&!r.active());
#endif
 unsigned prev=adcReads;assert(r.raw(0,true)&&adcReads==prev+Samples);
 assert(!r.raw(999,true)&&adcReads==prev+Samples);
 puts("PASS runtime: no hardware read before opt-in, raw rate guard, RTC cadence and disabled fallback");
}
