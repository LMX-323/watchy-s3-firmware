#include "battery_full.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
int main(){
 static_assert(WATCHY_BAT_FULL_CUTOFF_PRESET_3200==1,"test requires explicit preset");
 static_assert(WATCHY_BAT_FULL_STOP_MV==3200,"candidate battery-side cutoff");
 static_assert(WATCHY_BAT_FULL_VERIFIED==0&&WATCHY_BAT_FULL_PLATFORM_VERIFIED==0,"real gates remain locked");
 assert(!batfull::ready());
 // Synthetic boundary cases only; no real calibration or charge polarity.
 batlog::Sample s{2400,2400,2400,3000,3000,3000,1,uint8_t(batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated),3201};
 assert(batfull::decide(s,false,4100,WATCHY_BAT_FULL_STOP_MV)==batfull::Result::Continue);
 s.cellMv=3200;assert(batfull::decide(s,false,4100,WATCHY_BAT_FULL_STOP_MV)==batfull::Result::Complete);
 s.cellMv=3199;assert(batfull::decide(s,false,4100,WATCHY_BAT_FULL_STOP_MV)==batfull::Result::Complete);
 assert(batfull::decide(s,true,4100,WATCHY_BAT_FULL_STOP_MV)==batfull::Result::Fault);
 const auto valid=s.flags;s.flags=uint8_t(valid&~batlog::Calibrated);assert(batfull::decide(s,false,4100,3200)==batfull::Result::Fault);
 s.flags=valid|batlog::RailSuspect;s.rawMin=s.rawMedian=s.rawMax=4095;s.mvMin=s.mvMedian=s.mvMax=3134;
 assert(batfull::decide(s,false,4100,3200)==batfull::Result::Fault);
 s.flags=valid|batlog::Charging;assert(batfull::decide(s,false,4100,3200)==batfull::Result::Fault);
 s.flags=valid&~batlog::ChargeKnown;assert(batfull::decide(s,false,4100,3200)==batfull::Result::Fault);
 puts("PASS explicit 3200 mV candidate, both gates locked, synthetic boundary, first sample/unknown-calibration/saturation/charging faults");
}
