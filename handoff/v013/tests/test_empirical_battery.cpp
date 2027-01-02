#include "battery_runtime.hpp"
#include <cassert>
#include <cstdio>
unsigned pinReads=0,adcReads=0,pinModes=0,adcConfigs=0,mockAdc=3134,mockRawAdc=4095,rawAdcReads=0;
int mockCharge=1;
MockSerial Serial;
using namespace lab::battery;
static Quality q(int v){uint16_t a[Samples];for(auto& x:a)x=v;return summarize(a);}
static Observation estimate(int mv,int code,bool usb=false){
 Calibration c;auto a=q(mv);return withEmpirical(interpret(a,c,1,usb),a,q(code),c,1,usb);
}
int main(){
 for(auto p:EmpiricalCurve)assert(empiricalPercent(p.mv)==p.pct);
 for(int mv=2100;mv<3209;++mv)assert(empiricalPercent(mv)<=empiricalPercent(mv+1));
 auto o=estimate(3134,4095);assert(o.pctKnown&&o.pct==100&&o.pctSaturated&&!o.known&&!o.calibrated);
 // Saturation is display-only voltage information, but permits low-power
 // TF browsing under the same >=20% empirical reserve as native steps.
 assert(storageBrowsePower(false,o.known,o.bars,o.pctKnown,o.pct,o.pctSaturated));
 assert(storageBrowsePower(true,false,0,false,0,false));
 assert(!storageBrowsePower(false,false,0,false,0,false));
 assert(!storageBrowsePower(false,true,0,true,100,false));
 assert(!storageBrowsePower(false,false,0,true,19,false));
 assert(storageBrowsePower(false,false,0,true,20,false));
 assert(!storageBrowsePower(false,false,0,true,101,false));
 assert(!storageBrowsePower(false,false,0,true,80,true));
 assert(storageBrowsePower(false,true,2,false,0,false));
 auto j=record({},true,1798559160,o);assert(j.flags==13&&validJournal(j,{},true,1798559160));
 auto cache=cached(j,{},true,1798559219,false);assert(cache.pctKnown&&cache.pct==100&&cache.pctSaturated&&!cache.known);
 assert(!cached(j,{},true,1798559219,true).pctKnown&&!cached(j,{},true,1798559221,false).pctKnown);
 auto corrupt=j;corrupt.bars=101<<8;corrupt.checksum=journalChecksum(corrupt);corrupt.complement=~corrupt.checksum;assert(!validJournal(corrupt,{},true,1798559160));
 assert(!estimate(3134,4095,true).pctKnown);
 o=estimate(3131,4086);assert(o.pctKnown&&o.pct==82&&!o.pctSaturated&&!o.known);
 o=estimate(2800,3460);assert(o.pctKnown&&o.pct==0&&o.known&&o.bars==0);
 o=estimate(2909,3623);assert(o.pctKnown&&o.pct==20&&o.known);
 auto b=record({},true,1798559160,o);assert(b.flags==7);auto bcache=cached(b,{},true,1798559161,false);assert(bcache.pct==20&&bcache.known&&bcache.pctKnown);
 assert(!estimate(3140,4095).pctKnown&&!estimate(3134,0).pctKnown);
 auto unstable=q(3134);unstable.low=3000;assert(!withEmpirical({},unstable,q(4095),{},1,false).pctKnown);
 auto mixed=q(4089);mixed.high=4095;assert(!withEmpirical({},q(3131),mixed,{},1,false).pctKnown);
 Calibration c;c.adcLow=1800;c.adcHigh=2900;c.cellLow=3100;c.cellHigh=4200;c.chargeActive=0;assert(c.valid());assert(!withEmpirical(interpret(q(2700),c,1,false),q(2700),q(3500),c,1,false).pctKnown);
 Runtime r;assert(!r.poll(0,1798559160,[]{return false;},o)&&adcReads==0&&rawAdcReads==0);
 assert(r.poll(0,1798559160,[]{return true;},o)&&o.pct==100&&rawAdcReads==9&&adcReads==9);
 assert(!r.poll(59999,1798559219,[]{return true;},o)&&rawAdcReads==9);
 mockAdc=2909;assert(r.poll(60000,1798559220,[]{return true;},o)&&o.pct==20&&rawAdcReads==9);
 Runtime rr;mockAdc=3134;assert(rr.poll(0,1798559160,[]{return rawAdcReads<11;},o)&&!o.pctKnown&&!o.known);
 puts("PASS staged ADC empirical knots, saturation display-only, raw guard, low reserve, calibration isolation, RTC schema, no additional wakes");
}
