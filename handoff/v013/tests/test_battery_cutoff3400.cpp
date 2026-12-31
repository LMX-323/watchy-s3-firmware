#define WATCHY_BAT_FULL_CUTOFF_PRESET_3400 1
#include "battery_full.hpp"
#include <cassert>
#include <cstdio>
int main(){using namespace lab;static_assert(WATCHY_BAT_FULL_STOP_MV==3400,"candidate preset");assert(!batfull::ready());batlog::Sample s{};s.flags=batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated;
 s.cellMv=3401;assert(batfull::decide(s,false,4000,3400)==batfull::Result::Continue);
 s.cellMv=3400;assert(batfull::decide(s,false,4000,3400)==batfull::Result::Complete);
 s.flags|=batlog::RailSuspect;assert(batfull::decide(s,false,4000,3400)==batfull::Result::Fault);
 puts("PASS full 3400 candidate locked; boundary and saturation");
}
