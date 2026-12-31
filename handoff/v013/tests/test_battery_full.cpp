#include "battery_full.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
int main(){assert(!batfull::ready());batlog::Sample s{};s.flags=batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated;s.cellMv=4200;assert(batfull::decide(s,true,4100,3300)==batfull::Result::Continue);s.cellMv=3300;assert(batfull::decide(s,true,4100,3300)==batfull::Result::Fault);assert(batfull::decide(s,false,4100,3300)==batfull::Result::Complete);s.flags|=batlog::RailSuspect;assert(batfull::decide(s,false,4100,3300)==batfull::Result::Fault);s.flags^=batlog::RailSuspect;s.flags|=batlog::Charging;assert(batfull::decide(s,false,4100,3300)==batfull::Result::Fault);
 batfull::Session j{};j.epoch=j.last=1800000000;j.nonce=7;j.nonce2=8;j.check=batfull::seal(j);assert(batfull::valid(j));
 assert(!batfull::expired(j,j.epoch+899,899));assert(batfull::expired(j,j.epoch+900,900));assert(batfull::expired(j,j.epoch,900));
 j.rows=1;j.last=j.epoch+20;j.budget=20;j.lastBudget=20;j.check=batfull::seal(j);assert(!batfull::expired(j,j.last+419,419));assert(batfull::expired(j,j.last+420,420));assert(batfull::expired(j,j.last-1,0));
 assert(batfull::clockOK(j.last+30,j.last,31));assert(!batfull::clockOK(j.last,j.last,20));assert(!batfull::clockOK(j.last+120,j.last,20));
 j.wakeWall=j.last+40;j.seq=9;j.budget=60;j.check=batfull::seal(j);assert(batfull::recover(j,true,9,j.wakeWall+60));assert(j.budget==120);assert(!batfull::recover(j,false,9,j.wakeWall+60));assert(!batfull::recover(j,true,10,j.wakeWall+60));assert(!batfull::recover(j,true,9,j.wakeWall+91));
 for(unsigned i=0;i<6;i++){j.seq++;j.wakeWall+=60;j.check=batfull::seal(j);assert(batfull::recover(j,true,j.seq,j.wakeWall+60));}assert(batfull::expired(j,j.last+420,0));
 j.budget=batfull::TotalDeadline-1;j.lastBudget=j.budget;j.check=batfull::seal(j);assert(batfull::expired(j,j.last,1));++j.last;assert(!batfull::valid(j));
 using T=batfull::TerminalAction;
 assert(batfull::terminalAction(true,2499,0,false,false,false,false)==T::Wait);
 assert(batfull::terminalAction(true,2500,0,false,false,false,false)==T::SleepNoKeys);
 assert(batfull::terminalAction(false,0,9999,false,true,false,false)==T::Wait);
 assert(batfull::terminalAction(false,0,10000,false,true,false,false)==T::SleepNoKeys);
 assert(batfull::terminalAction(false,0,0,true,false,false,false)==T::SleepNoKeys);
 assert(batfull::terminalAction(false,0,0,false,false,false,false)==T::Render);
 assert(batfull::terminalAction(false,0,0,false,false,true,false)==T::SleepNoKeys);
 assert(batfull::terminalAction(false,0,0,false,false,true,true)==T::SleepWithKeys);
 puts("PASS terminal worker/BUSY/ACK deadline and fallback decisions");
 puts("PASS default lock, cutoff/charge/rail, missed-sample deadlines, monotonic stall and jump, trusted deep recovery and total bound");}
