#include "battery_full.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
int main(){assert(!batfull::ready());batlog::Sample s{};s.flags=batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated;s.cellMv=4200;assert(batfull::decide(s,true,4100,3300)==batfull::Result::Continue);s.cellMv=3300;assert(batfull::decide(s,true,4100,3300)==batfull::Result::Fault);assert(batfull::decide(s,false,4100,3300)==batfull::Result::Complete);s.flags|=batlog::RailSuspect;assert(batfull::decide(s,false,4100,3300)==batfull::Result::Fault);s.flags^=batlog::RailSuspect;s.flags|=batlog::Charging;assert(batfull::decide(s,false,4100,3300)==batfull::Result::Fault);batfull::Session j{1800000000,1800000300,0};j.check=batfull::seal(j);assert(batfull::valid(j));++j.last;assert(!batfull::valid(j));puts("PASS default locked, full start, low cutoff, charge and rail faults, retention check");}
