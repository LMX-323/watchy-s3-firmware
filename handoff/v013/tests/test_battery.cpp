#include "../Zhiyu/battery_observation.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace lab::battery;
int main(){
 uint16_t good[Samples]={2102,2100,2099,2101,2103,2100,2098,2100,2100};
 auto q=summarize(good);assert(q.good&&q.low==2098&&q.median==2100&&q.high==2103);
 uint16_t noisy[Samples]={2100,2100,2100,2100,2100,2100,2100,2100,2300};
 assert(!summarize(noisy).good);noisy[8]=4095;assert(!summarize(noisy).good);noisy[8]=0;assert(!summarize(noisy).good);
 uint16_t saturated[Samples]={3134,3134,3134,3134,3134,3134,3134,3134,3134};
 assert(boundedSample(0)==0&&boundedSample(3134)==3134&&boundedSample(65536)==65535);
 assert(!strcmp(qualityReason(summarize(saturated)),"adc-over-range"));
 assert(!strcmp(qualityReason(summarize(good)),"in-range"));
 assert(!strcmp(qualityReason(summarize(noisy)),"adc-under-range")||!strcmp(qualityReason(summarize(noisy)),"adc-spread"));
 Calibration none;assert(!none.valid()&&!interpret(summarize(saturated),none,0,false).known);
 auto rough=interpret(q,none,0,false);assert(rough.known&&!rough.chargeKnown&&!rough.calibrated&&rough.bars==0);
 q.median=2600;assert(interpret(q,none,1,false).bars==1);
 q.median=2900;assert(interpret(q,none,0,false).bars==2);
 assert(!interpret(q,none,0,true).known);
 assert(voltageBars(3200)==0&&voltageBars(3201)==1&&voltageBars(3600)==1&&voltageBars(3601)==2&&voltageBars(4000)==2&&voltageBars(4001)==3);
 assert(voltageBars(3601,1)==1&&voltageBars(3641,1)==2&&voltageBars(3590,2)==2&&voltageBars(3560,2)==1);
 Calibration c;c.adcLow=1800;c.adcHigh=2400;c.cellLow=3100;c.cellHigh=4200;c.chargeActive=0;
 assert(c.valid());q.median=2100;auto o=interpret(q,c,1,false);assert(o.known&&o.chargeKnown&&!o.charging&&o.cellMv==3650&&o.bars==2&&o.calibrated);
 assert(!interpret(q,c,0,false).known&&interpret(q,c,0,false).charging);
 assert(!interpret(q,c,1,true).known);assert(!interpret(q,c,-1,false).known);
 q.median=1799;assert(!interpret(q,c,1,false).known);q.median=2401;assert(!interpret(q,c,1,false).known);
 q.median=1800;assert(interpret(q,c,1,false).bars==0);q.median=2400;assert(interpret(q,c,1,false).bars==3);
 c.chargeActive=1;assert(!interpret(q,c,1,false).known);assert(interpret(q,c,0,false).known);
 c.chargeActive=-1;assert(!interpret(q,c,1,false).known);c.chargeActive=0;c.adcHigh=3200;assert(!interpret(q,c,1,false).known);
 assert(due(0,0,false)&&!due(59999,0,true)&&due(60000,0,true));
 assert(!due(10,UINT32_MAX-100,true)&&due(60000,UINT32_MAX-100,true));
 c.adcHigh=2400;assert(c.valid());q.median=2100;
 const uint64_t t=1798559160;
 const auto safe=interpret(q,c,1,false);
 const Journal j=record(c,true,t,safe);assert(validJournal(j,c,true,t));
 assert(!validJournal(j,c,false,t)&&!validJournal(j,c,true,t-1)&&!validJournal(j,c,true,0));
 assert(!retainedDue(j,t+59)&&retainedDue(j,t+60));
 assert(cached(j,c,true,t+60,false).known&&cached(j,c,true,t+60,false).bars==2);
 assert(!cached(j,c,true,t+61,false).known&&!cached(j,c,true,t,true).known&&!cached(j,c,false,t,false).known);
 assert(!cached(j,c,true,t,false).chargeKnown);
 auto changed=c;changed.adcHigh++;assert(!validJournal(j,changed,true,t));
 auto broken=j;broken.complement^=1;assert(!validJournal(broken,c,true,t));
 broken=j;broken.bars=9;assert(!validJournal(broken,c,true,t));
 broken=j;broken.magic=0;assert(!validJournal(broken,c,true,t));
 auto off=record(c,false,t,safe);assert(validJournal(off,c,true,t)&&off.flags==0&&!cached(off,c,true,t,false).known);
 auto empty=record(c,true,0,Observation{});assert(validJournal(empty,c,true,t)&&retainedDue(empty,t)&&!cached(empty,c,true,t,false).known);
 auto charge=record(c,true,t,interpret(q,c,0,false));assert(validJournal(charge,c,true,t)&&!cached(charge,c,true,t,false).known&&!retainedDue(charge,t+59));
 puts("PASS battery rough & calibrated bands, hysteresis, saturation 3134, USB/charge, RTC cache and OFF retention");
}
