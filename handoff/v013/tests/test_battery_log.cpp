#include "../Zhiyu/battery_runtime.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
unsigned pinReads=0,adcReads=0,pinModes=0,adcConfigs=0,mockAdc=2100,mockRawAdc=2000,rawAdcReads=0;
int mockCharge=1;MockSerial Serial;
constexpr uint64_t t=1798559160;
int main(){
 batlog::Journal j{};batlog::Recorder r(j);assert(!r.active()&&!r.due(t,true,true,true));
 assert(!r.arm(3,t)&&!r.arm(1,0)&&r.arm(1,t)&&!r.arm(1,t));
 assert(!r.due(t+1,false,true,true)&&!r.due(t+2,true,true,false)&&r.due(t+20,true,true,true));
 battery::Runtime normal;batlog::Sample s{};const auto original=normal.journal();
 assert(normal.logRead([]{return true;},s)&&s.mvMedian==2100&&s.rawMedian==2000&&(s.flags&batlog::MvValid)&&(s.flags&batlog::RawValid));
 assert(adcReads==9&&rawAdcReads==9&&pinModes==1&&adcConfigs==2&&normal.journal().magic==original.magic);
 assert(r.append({uint32_t(t+20),50,300,s,0,0})&&r.journal().count==1&&!r.due(t+79,true,true,true)&&r.due(t+80,true,true,true));
 r.checkpoint(7);batlog::Recorder rtc(j);assert(rtc.restore(true,false,7,t+81)&&rtc.active()&&r.journal().count==1);
 mockAdc=3134;mockRawAdc=4095;assert(normal.logRead([]{return true;},s)&&!(s.flags&batlog::MvValid)&&(s.flags&batlog::RailSuspect)&&!(s.flags&batlog::Calibrated));
 assert(r.append({uint32_t(t+81),55,360,s,0,0}));assert(!r.due(t+90,false,true,true)&&!r.active()&&r.journal().why==batlog::End::Usb&&r.journal().count==2);
 r.checkpoint(8);assert(r.restore(true,false,8,t+91)&&r.journal().count==2&&!r.active());
 auto corrupt=j;corrupt.rows[0].sample.mvMedian++;batlog::Recorder cr(corrupt);assert(!cr.restore(true,false,8,t+91)&&corrupt.magic==0);
 auto mismatched=j;batlog::Recorder mm(mismatched);assert(!mm.restore(true,false,9,t+91));
 auto cold=j;batlog::Recorder cc(cold);assert(!cc.restore(false,false,0,t+91));
 r.clear();assert(r.arm(15,t)&&r.due(t+20,true,true,true));assert(r.append({uint32_t(t+20),0,0,s,0,0}));
 assert(!r.due(t+20+batlog::MaxAge,true,true,true)&&r.journal().why==batlog::End::Limit);
 r.clear();assert(r.arm(5,t)&&!r.due(t+batlog::ArmWait,false,true,true)&&r.journal().why==batlog::End::Limit);
 r.clear();assert(r.arm(1,t)&&!r.due(t+1,true,false,true)&&r.journal().why==batlog::End::Load);
 r.clear();assert(r.arm(1,t)&&r.append({uint32_t(t+20),0,0,s,0,0}));assert(!r.due(t+1,true,true,true)&&r.journal().why==batlog::End::Time&&r.journal().endEpoch==t+20);
 r.clear();assert(r.arm(1,t)&&r.append({uint32_t(t+20),0,0,s,0,0}));assert(r.restore(false,true,0,t+21)&&r.journal().why==batlog::End::Reset&&!r.active());
 r.clear();assert(r.arm(1,t));for(unsigned i=0;i<batlog::Capacity;i++)assert(r.append({uint32_t(t+20+i*60),0,0,s,0,0}));assert(!r.active()&&r.journal().why==batlog::End::Full&&r.journal().count==batlog::Capacity);
 r.clear();assert(r.arm(1,t));s.flags=batlog::Charging|batlog::ChargeKnown;assert(!r.append({uint32_t(t+20),0,0,s,0,0})&&!r.active()&&r.journal().why==batlog::End::Charge&&r.journal().count==0);
 r.clear();assert(r.arm(1,t));s.flags=batlog::Calibrated;s.cellMv=3190;assert(r.append({uint32_t(t+20),0,0,s,0,0})&&!r.active()&&r.journal().why==batlog::End::CalibratedLow);
 r.clear();assert(r.arm(5,t,batlog::Profile::Awake)&&!r.preventSleep()&&r.due(t+20,true,true,true,100));s.flags=0;s.cellMv=0;assert(r.append({uint32_t(t+20),0,0,s,0,0},100)&&r.preventSleep());assert(!r.due(t+21,true,true,true,100+batlog::AwakeAge*1000u)&&!r.preventSleep()&&r.journal().why==batlog::End::Limit);
 r.clear();assert(r.arm(1,t,batlog::Profile::Awake)&&r.append({uint32_t(t+20),0,0,s,0,0},UINT32_MAX-100u));assert(r.preventSleep());assert(!r.due(t+21,true,true,true,uint32_t(UINT32_MAX-100u+batlog::AwakeAge*1000u))&&!r.preventSleep());
 r.clear();assert(r.arm(5,t,batlog::Profile::Awake)&&r.append({uint32_t(t+20),0,0,s,0,0},200));r.checkpoint(7);assert(r.restore(true,false,7,t+21)&&!r.preventSleep()&&r.journal().why==batlog::End::Reset);
 r.clear();assert(r.arm(5,t,batlog::Profile::Awake)&&r.append({uint32_t(t+20),0,0,s,0,0},200));r.stop(batlog::End::User,t+21);assert(!r.preventSleep());
 const auto before=normal.journal();unsigned check=0;const auto reads=rawAdcReads;assert(!normal.logRead([&]{return ++check<23;},s)&&rawAdcReads<reads+9&&normal.journal().magic==before.magic);
 normal.stop();const auto total=adcReads;assert(!normal.logRead([]{return true;},s)&&adcReads==total);
 std::printf("PASS bounded RTC log %zu bytes, CRC/sequence/time, USB/charge/load/restart/limit/capacity, rail without false voltage, BAT OFF and ADC mid-batch abort\n",sizeof j);
}
