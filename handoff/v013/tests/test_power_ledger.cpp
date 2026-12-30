#include "../Zhiyu/power_ledger.hpp"
#include <cassert>
#include <cstdio>
#include <type_traits>
using namespace lab::power;
int main(){
 static_assert(std::is_trivial<Journal>::value,"RTC no-init journal must be POD");
 Journal zero{};Ledger l;
 assert(!l.begin(100,Panel,zero,false,0,0));
 l.observe(400,Panel|BleOwner);l.observe(600,BleOwner|BleReady);l.observe(900,0);auto a=l.status(1200);
 assert(a.awake==1100&&a.byFlag[1]==500&&a.byFlag[2]==500&&a.byFlag[3]==300&&a.idle==300&&a.deepWindow==0);
 auto j=l.checkpoint(1300,7);assert(valid(j,true,7)&&!valid(j,false,7)&&!valid(j,true,8));
 Ledger next;assert(next.begin(10,Usb,j,true,7,50000));auto b=next.status(110);
 assert(b.awake==1300&&b.deepWindow==50000&&b.deepWakes==1&&b.byFlag[0]==100&&b.idle==400);
 // Distinct trusted wake sequence, corruption, or invalid deep resets are rejected.
 auto corrupt=j;corrupt.totals.awake++;Ledger c;assert(!c.begin(0,0,corrupt,true,7,10000));assert(c.status(0).deepWindow==0);
 Ledger warm;assert(!warm.begin(0,0,j,false,7,99999));assert(warm.status(100).awake==100);
 // RTC no-init sequence must not resurrect a rejected sleep callback via warm reset.
 assert(!warm.begin(0,0,j,true,6,10000));
 // Rollover and overlapping owner states. No fabricated power/current.
 Ledger wrap;assert(!wrap.begin(UINT32_MAX-500,StepActive|SensorOwner,zero,false,0,0));wrap.observe(499,StepActive|SensorOwner);auto t=wrap.status(499);
 assert(t.awake==1000&&t.byFlag[5]==1000&&t.byFlag[7]==1000&&t.idle==0);
 wrap.observe(1000,0);wrap.reset(1000,0);auto r=wrap.status(1200);assert(r.awake==200&&r.idle==200&&r.byFlag[5]==0&&r.deepWakes==0);
 assert(plus(UINT64_MAX-1,100)==UINT64_MAX);
 puts("PASS power ledger overlapping flags, rollover, trusted matching deep sequence, CRC, reset, rejected/warm/corrupt retention, saturation");
}
