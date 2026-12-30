#include "../Zhiyu/battery_runtime.hpp"
// Portable sleep policy (without Arduino hardware back-end), same guard class
// compiled into the staged Zhiyu entry.
#include "../Zhiyu/sleep_runtime.hpp"
#include <cassert>
#include <cstdio>
unsigned pinReads=0,adcReads=0,pinModes=0,adcConfigs=0,mockAdc=2100,mockRawAdc=4095,rawAdcReads=0;
int mockCharge=1;MockSerial Serial;
using namespace lab::battery;using namespace lab::sleepdetail;
int main(){
 constexpr uint64_t t=1798559160;
 UsbGuard u;Runtime r;Observation o;uint32_t ms=100;bool host=false;
 u.begin(ms,false);auto clear=[&](){return u.batteryClear(ms,host);};
 // Cold, not-yet-enumerated: wait through existing startup window only.
 assert(!r.poll(ms,t,clear,o)&&adcReads==0);
 ms+=19999;assert(!r.poll(ms,t+19,clear,o)&&adcReads==0);
 ms++;assert(r.poll(ms,t+20,clear,o)&&o.known&&adcReads==Samples);
 // Observed host blocks and brief false cannot authorize the ADC. A subsequent
 // true/RX resets the guard just as SleepRuntime sees host or queued serial.
 host=true;ms+=1;assert(!clear());host=false;ms+=1;assert(!clear());
 ms+=19000;host=true;assert(!clear());host=false;ms+=19999;assert(!clear());ms++;assert(clear());
 // Verified deep wake need not waste its existing short timer-wake interval.
 UsbGuard deep;deep.begin(0,true);assert(deep.batteryClear(0,false));
 deep.observe(50,true);assert(!deep.batteryClear(51,false));assert(!deep.batteryClear(20049,false));assert(deep.batteryClear(20050,false));
 // Monotonic wrap at startup and while host disconnects.
 UsbGuard wrap;wrap.begin(UINT32_MAX-1000,false);assert(!wrap.batteryClear(500,false));assert(wrap.batteryClear(19000,false));
 wrap.observe(UINT32_MAX-99,true);assert(!wrap.batteryClear(19899,false));assert(wrap.batteryClear(19900,false));
 // Simulate host reappearing after each of the 9 ADC reads including the last
 // read: no full batch or partial estimate can enter retained/UI state, and
 // automatic retry waits for the stable-disconnect window.
 for(unsigned i=1;i<=Samples;++i){
  UsbGuard g;g.begin(0,true);Runtime candidate;Observation value;uint32_t now=1000;const unsigned before=adcReads;
  bool plugged=false;auto live=[&](){return g.batteryClear(now,plugged||adcReads>=before+i);};
  assert(candidate.poll(now,t,live,value)&&!value.known&&!value.chargeKnown);
  assert(adcReads==before+i&&candidate.journal().flags==1);
  assert(!candidate.poll(now+5,t,live,value)&&adcReads==before+i);
  auto disconnected=[&](){return g.batteryClear(now,false);};
  now+=19999;assert(!candidate.poll(now,t+19,disconnected,value));
  now++;assert(candidate.poll(now,t+20,disconnected,value)&&value.known&&adcReads==before+i+Samples);
 }
 // Recheck after complete acquisition immediately before publish.
 UsbGuard g;g.begin(0,true);Runtime c;unsigned checks=0;uint32_t now=1;
 auto post=[&](){++checks;return g.batteryClear(now,checks>=22);};
 // current sequence: initial gate, acquisition gate, 18 intra-batch checks,
 // post-acquisition check, final publish gate = 22.
 assert(c.poll(now,t,post,o)&&!o.known&&checks==22&&c.journal().flags==1);
 // Explicit RAW lookup works through even a closed guard without changing
 // automatic state or RTC OFF; restore also keeps OFF on trusted reset.
 c.stop();auto j=c.journal();unsigned begin=adcReads;assert(c.raw(100,true)&&adcReads==begin+Samples&&rawAdcReads==Samples&&c.journal().flags==0);
 assert(!c.poll(30000,t+30,[]{return true;},o));Runtime off;assert(!off.restore(j,true,true,t+30,true).known&&!off.active());
 puts("PASS cold startup, verified deep, USB/RX history, 20s stable disconnect, millis rollover, all 9 mid-batch reconnects, final recheck, BAT RAW/OFF");
}
