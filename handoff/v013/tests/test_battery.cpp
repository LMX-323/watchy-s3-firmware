#include "../Zhiyu/battery_observation.hpp"
#include <cassert>
#include <cstdio>
using namespace lab::battery;
int main(){
 uint16_t good[Samples]={2102,2100,2099,2101,2103,2100,2098,2100,2100};
 auto q=summarize(good);assert(q.good&&q.low==2098&&q.median==2100&&q.high==2103);
 uint16_t noisy[Samples]={2100,2100,2100,2100,2100,2100,2100,2100,2300};
 assert(!summarize(noisy).good);noisy[8]=4095;assert(!summarize(noisy).good);noisy[8]=0;assert(!summarize(noisy).good);
 Calibration none;assert(!none.valid()&&!interpret(q,none,0,false).known);
 Calibration c;c.adcLow=1800;c.adcHigh=2400;c.cellLow=3300;c.cellHigh=4200;c.chargeActive=0;
 assert(c.valid());auto o=interpret(q,c,1,false);assert(o.known&&o.chargeKnown&&!o.charging&&o.cellMv==3750&&o.pct==50);
 assert(!interpret(q,c,0,false).known&&interpret(q,c,0,false).charging);
 assert(!interpret(q,c,1,true).known);assert(!interpret(q,c,-1,false).known);
 q.median=1799;assert(!interpret(q,c,1,false).known);q.median=2401;assert(!interpret(q,c,1,false).known);
 q.median=1800;assert(interpret(q,c,1,false).pct==0);q.median=2400;assert(interpret(q,c,1,false).pct==100);
 c.chargeActive=1;assert(!interpret(q,c,1,false).known);assert(interpret(q,c,0,false).known);
 c.chargeActive=-1;assert(!c.valid());c.chargeActive=0;c.adcHigh=3200;assert(!c.valid());
 assert(due(0,0,false)&&!due(59999,0,true)&&due(60000,0,true));
 assert(!due(10,UINT32_MAX-100,true)&&due(60000,UINT32_MAX-100,true));
 c.adcHigh=2400;assert(c.valid());q.median=2100;
 const uint64_t t=1798559160;
 const auto safe=interpret(q,c,1,false);
 const Journal j=record(c,true,t,safe);assert(validJournal(j,c,true,t));
 assert(!validJournal(j,c,false,t)&&!validJournal(j,c,true,t-1)&&!validJournal(j,c,true,0));
 assert(!retainedDue(j,t+59)&&retainedDue(j,t+60));
 assert(cached(j,c,true,t+60,false).known&&cached(j,c,true,t+60,false).pct==50);
 assert(!cached(j,c,true,t+61,false).known&&!cached(j,c,true,t,true).known&&!cached(j,c,false,t,false).known);
 assert(!cached(j,c,true,t,false).chargeKnown);
 auto changed=c;changed.adcHigh++;assert(!validJournal(j,changed,true,t));
 auto broken=j;broken.complement^=1;assert(!validJournal(broken,c,true,t));
 broken=j;broken.pct=90;assert(!validJournal(broken,c,true,t));
 broken=j;broken.magic=0;assert(!validJournal(broken,c,true,t));
 assert(!validJournal(record(c,false,t,safe),c,true,t));
 auto empty=record(c,true,0,Observation{});assert(validJournal(empty,c,true,t)&&retainedDue(empty,t)&&!cached(empty,c,true,t,false).known);
 auto charge=record(c,true,t,interpret(q,c,0,false));assert(validJournal(charge,c,true,t)&&!cached(charge,c,true,t,false).known&&!retainedDue(charge,t+59));
 puts("PASS battery quality, calibration, charge, USB, coarse proxy, rate/wrap, RTC opt-in/corruption/fingerprint and cache freshness");
}
