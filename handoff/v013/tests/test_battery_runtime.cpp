#include "../Zhiyu/battery_runtime.hpp"
#include <cassert>
#include <cstdio>
unsigned pinReads=0,adcReads=0,pinModes=0,adcConfigs=0,mockAdc=2100,mockRawAdc=4095,rawAdcReads=0;
int mockCharge=1;
MockSerial Serial;
using namespace lab::battery;
int main(){
 constexpr uint64_t t=1798559160;
 Runtime r;Observation o;
 assert(r.active()&&!r.poll(0,t,[]{return false;},o)&&adcReads==0&&pinReads==0&&pinModes==0);
 assert(r.poll(0,t,[]{return true;},o)&&o.known&&adcReads==Samples);
#ifdef WATCHY_TEST_CALIBRATED
 assert(o.bars==2&&o.chargeKnown&&o.calibrated);
#else
 assert(o.bars==0&&!o.chargeKnown&&!o.calibrated);
#endif
 auto j=r.journal();assert(!r.poll(59999,t+59,[]{return true;},o));
 Runtime deep;
 auto cache=deep.restore(j,true,true,t+59,false);
 assert(deep.active()&&cache.known&&cache.bars==o.bars&&!cache.chargeKnown&&adcReads==Samples);
 assert(!deep.poll(0,t+59,[]{return true;},o)&&adcReads==Samples);
 assert(deep.poll(1000,t+60,[]{return true;},o)&&adcReads==2*Samples&&o.known);
 Runtime warm;assert(!warm.restore(j,true,false,t+59,false).known&&warm.active());
 Runtime cold;assert(!cold.restore(j,false,false,t+59,false).known&&cold.active());
 Runtime usb;assert(!usb.restore(j,true,true,t+59,true).known&&usb.active()&&usb.journal().flags==1);
 Runtime reversed;assert(!reversed.restore(j,true,true,t-1,false).known&&reversed.active());
 deep.stop();assert(!deep.active()&&deep.journal().flags==0&&!deep.poll(61000,t+121,[]{return true;},o));
 Runtime retainedOff;assert(!retainedOff.restore(deep.journal(),true,true,t+121,false).known&&!retainedOff.active());
 assert(retainedOff.start()&&retainedOff.active());
 mockAdc=3134;assert(retainedOff.poll(0,t+121,[]{return true;},o)&&!o.known);
 assert(retainedOff.journal().flags==1);
 assert(rawAdcReads==0); // automatic polling never performs raw code diagnostic conversions
 mockAdc=65536u+2100u;Runtime widened;assert(widened.poll(0,t+122,[]{return true;},o)&&!o.known&&rawAdcReads==0);
 unsigned prev=adcReads;assert(r.raw(0,true)&&adcReads==prev+Samples&&rawAdcReads==Samples);
 assert(!r.raw(999,true)&&adcReads==prev+Samples&&rawAdcReads==Samples);
 // Public maintenance review is diagnostics only; no ADC/direction writes,
 // no effective calibration or cache changes, and BAT OFF remains OFF.
 const auto beforeJournal=retainedOff.journal();const unsigned beforeAdc=adcReads,beforePin=pinReads,beforeMode=pinModes,beforeConf=adcConfigs;
 Runtime::calInfo();assert(Runtime::calCheck("1900 3300 2650 4200 2275 3750 -1"));assert(!Runtime::calCheck("1900 3300 bad"));
 assert(adcReads==beforeAdc&&pinReads==beforePin&&pinModes==beforeMode&&adcConfigs==beforeConf);
 const auto afterJournal=retainedOff.journal();assert(beforeJournal.flags==afterJournal.flags&&beforeJournal.checksum==afterJournal.checksum&&beforeJournal.calibration==afterJournal.calibration);
 puts("PASS BAT CAL INFO/CHECK command targets have no hardware or journal side effects");
 puts("PASS battery runtime default ON, no USB sampling, interval, RTC OFF, saturation, raw diagnostic rate");
}
