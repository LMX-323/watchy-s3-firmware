#include <cassert>
#include <cstdio>
#include <cstring>
#include "battery_cpu.hpp"
using namespace lab;
static batlog::Sample good(unsigned cell){batlog::Sample s{};s.flags=batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated;s.cellMv=uint16_t(cell);return s;}
int main(){using namespace batcpu;Control c;constexpr uint64_t base=1800000000;
 batlog::Journal j{};batlog::Recorder rtc(j);assert(rtc.arm(1,base,batlog::Profile::Cpu));rtc.checkpoint(9);assert(rtc.restore(true,false,9,base+10));assert(!rtc.active()&&rtc.journal().why==batlog::End::Reset);assert(!strcmp(batlog::profileName(batlog::Profile::Cpu),"cpu-test"));
 assert(!c.arm(10,base,5,false));
 if(!gates()){assert(!c.arm(10,base,5,true));puts("PASS CPU default locks");return 0;}
 assert(!c.arm(10,base,20,true));assert(c.arm(10,base,5,true));
 assert(!c.burn(11,true,true,false));assert(!c.due(11,true,true));
 assert(!c.service(1010,base+1,false,false,true)&&c.offline);
 assert(c.service(2010,base+2,true,false,true)&&c.why==Why::Usb);
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);
 assert(c.due(1010,true,true));auto bad=good(3800);bad.flags|=batlog::RailSuspect;bad.rawMedian=4095;bad.mvMedian=3134;
 c.accept(bad,1010);assert(!c.active()&&!c.terminal&&!c.burn(1020,true,true,false)&&c.why==Why::Read);
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3400),1010);assert(c.terminal&&c.why==Why::Low);
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3649),1010);assert(!c.active()&&c.why==Why::StartLow);
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3650),1010);assert(c.running()&&c.burn(1010,true,true,false));assert(!c.burn(1010,true,true,true)&&!c.burn(1010,false,true,false)&&!c.burn(1010,true,false,false));
 assert(c.logDue(base+1));c.lastLogWall=base+1;assert(!c.logDue(base+60)&&c.logDue(base+61));
 assert(!c.due(6009,true,true)&&c.due(6010,true,true));c.accept(good(3401),6010);assert(c.running());c.accept(good(3400),11010);assert(c.terminal&&!c.burn(11010,true,true,false));
 assert(c.arm(10,base,15,true));c.service(1010,base+1,false,true,true);c.accept(good(3700),1010);assert(c.service(13010,base+13,false,true,true)&&c.terminal&&c.why==Why::Read);
 assert(c.arm(10,base,5,true));assert(c.service(120010,base+120,false,false,true)&&c.why==Why::Limit);
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3700),1010);assert(c.service(2010,base+42,false,true,true)&&c.terminal&&c.why==Why::Clock);
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3700),1010);assert(c.service(2010,base+2,false,true,false)&&c.terminal&&c.why==Why::Guard);
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3700),1010);assert(c.service(2010,base+2,true,false,true)&&c.why==Why::Usb&&!c.burn(2010,true,true,false));
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3700),1010);assert(c.stop(Why::User)&&!c.burn(1010,true,true,false));
 assert(c.arm(10,base,5,true));c.service(1010,base+1,false,true,true);c.accept(good(3700),1010);assert(c.service(300010,base+300,false,true,true)&&c.why==Why::Limit);
 puts("PASS CPU simulated gates, initial USB/reconnect, saturation, 3650 start, 3401/3400 stop, guard, clock, deadline, manual, screen/log cadence");
}
