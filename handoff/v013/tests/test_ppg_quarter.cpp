#define WATCHY_PPG_D8B_LITE 1
#include "ppg_background.hpp"
#include "sleep_runtime.hpp"
#include <cassert>
#include <iostream>
using namespace lab::ppgbg;
constexpr uint64_t E=1800000000; // UTC quarter boundary
constexpr uint64_t Q=E+900;
static void enroll(Schedule& s,uint64_t now=E){
 s.restore({},false,now);assert(!s.configure(15,now));
 assert(!s.verifyManual(now,0,650,true));assert(!s.verifyManual(now,75,650,false));
 assert(s.verifyManual(now,73,428,true)&&s.configure(15,now));
}
void optInAndAlignment(){
 Schedule s;enroll(s);
 assert(s.journal().nextEpoch==Q);
 assert(!s.nextPrewake(Q-61)&&s.nextPrewake(Q-60)==Q-20&&s.nextPrewake(Q-21)==Q-20);
 assert(!s.nextPrewake(Q-20)&&!s.due(Q-21)&&s.due(Q-20)&&s.due(Q-15)&&!s.due(Q-14));
 assert(s.claim(Q-20)&&!s.journal().magic);assert(!s.claim(Q-19)&&!s.due(Q-15));
 assert(!s.accept(Q-1,73,430,true)); // malformed result consumes slot, cannot retry
 assert(s.journal().magic==Magic&&!s.accept(Q-1,75,430,true));
 assert(!s.due(Q)&&s.journal().nextEpoch==Q+900);
}
void publication(){
 Schedule s;enroll(s);assert(s.claim(Q-17));
 assert(s.accept(Q-3,80,420,true));assert(!s.latest(Q-3).valid);
 assert(s.awaitingPublication(Q-3)&&!s.journal().magic);assert(!s.accept(Q-2,85,425,true));
 assert(s.observeClock(Q-1)&&!s.latest(Q-1).valid);
 assert(s.observeClock(Q)&&s.latest(Q).valid&&s.latest(Q).ratio==420&&!s.awaitingPublication(Q));
 assert(s.journal().resultEpoch==Q&&s.journal().magic==Magic);
 assert(s.latest(Q+1799).valid&&s.latest(Q+1799).ageMinutes==29);
 assert(!s.latest(Q+1800).valid);
 auto saved=s.journal();
 Schedule deep;deep.restore(saved,true,Q+600);assert(deep.latest(Q+600).valid&&deep.latest(Q+600).ageMinutes==10);
 assert(deep.claim(Q+880)&&deep.accept(Q+896,35,0,true)); // HR only replaces—not reuses—raw optical R
 assert(deep.latest(Q+899).ratio==420);
 assert(deep.observeClock(Q+900)&&deep.latest(Q+900).valid&&deep.latest(Q+900).bpm==35&&deep.latest(Q+900).ratio==0);
 assert(deep.observeClock(Q+2700)&&!deep.latest(Q+2700).valid);
 assert(deep.configure(0,Q+2700)&&!deep.interval()&&deep.verified());
}
void noCatchupAndClock(){
 Schedule s;enroll(s,Q-19);assert(s.journal().nextEpoch==Q+900); // late configuration
 assert(s.configure(15,Q)&&s.journal().nextEpoch==Q+900); // no interval postponement
 assert(s.observeClock(Q+887)&&!s.due(Q+887)&&s.journal().nextEpoch==Q+1800);
 assert(s.claim(Q+1780)&&s.accept(Q+1794,80,430,true));
 assert(s.observeClock(Q+1799));assert(s.observeClock(Q+1801)&&!s.latest(Q+1801).valid); // missed exact publication
 assert(s.claim(Q+2680)&&!s.accept(Q+2700,80,430,true)); // compute missed deadline
 assert(!s.latest(Q+2700).valid);
 assert(!s.observeClock(Q+2699)&&!s.interval()&&!s.verified());
 enroll(s);assert(!s.observeClock(0)&&!s.verified());
}
void verifyAndRetention(){
 Schedule s;enroll(s);assert(!s.batteryAllowed(false,false,0)&&!s.batteryAllowed(true,true,1));
 assert(!s.batteryAllowed(false,true,0)&&s.batteryAllowed(false,true,1));
 assert(s.setAllowUnknownBattery(true)&&s.batteryAllowed(false,false,0));
 auto j=s.journal();Schedule d;d.restore(j,true,Q-19);
 assert(d.due(Q-19)&&d.verified()&&d.allowUnknownBattery());
 assert(d.claim(Q-19));auto inFlight=d.journal();assert(!inFlight.magic);
 Schedule warm;warm.restore(j,false,Q-19);assert(!warm.interval()&&!warm.verified());
 warm.restore(inFlight,true,Q-19);assert(!warm.interval());
 assert(d.accept(Q-3,70,400,true));warm.restore(d.journal(),true,Q-3);assert(!warm.interval());
 assert(d.observeClock(Q)&&d.latest(Q).valid);auto good=d.journal();
 warm.restore(good,true,Q+1);assert(warm.latest(Q+1).valid);
 good.checksum^=1;warm.restore(good,true,Q+1);assert(!warm.interval());
 assert(d.claim(Q+880)&&!d.accept(Q+894,190,425,true));assert(d.journal().magic==Magic&&d.latest(Q+894).valid);
 assert(d.configure(0,Q+895)&&!d.allowUnknownBattery()&&!d.latest(Q+895).valid);
 assert(!d.configure(5,Q+895)&&!intervalValid(1)&&!intervalValid(30)&&nextInterval(0,true)==15&&nextInterval(15,true)==0);
}
void sleepTargetSafety(){
 using namespace lab::sleepdetail;
 Gate g{};g.enabled=g.trusted=g.panelReady=g.uiIdle=g.keysReleased=g.usbClear=g.graceDone=true;
 g.nowUs=(Q-60)*kSecond+1000000u;g.renderedEpoch=g.nowUs/kSecond;g.prewakeEpoch=Q-20;
 assert(sleepTarget(g)==(Q-20)*kSecond);
 Retained r=record(1,g.nowUs,sleepTarget(g),E);
 assert(validRecord(r)&&prewakeTarget(r.startUs,r.targetUs));
 assert(restore(r,Wake::Timer,r.targetUs+1000000u,0)&&!restore(r,Wake::Timer,r.targetUs+11*kSecond,0));
 assert(!restore(r,Wake::Cold,r.targetUs,0));assert(restore(r,Wake::Keys,r.targetUs-kSecond,1ULL<<7));
 assert(!validRecord(record(1,g.nowUs,(Q-21)*kSecond,E)));
 g.prewakeEpoch=Q-21;assert(sleepTarget(g)==Q*kSecond);
 g.prewakeEpoch=Q-20;g.uiIdle=false;assert(!sleepTarget(g));
 g.uiIdle=true;g.usbClear=false;assert(!sleepTarget(g));
 g.usbClear=true;g.nowUs=(Q-20)*kSecond-249999;g.renderedEpoch=g.nowUs/kSecond;
 assert(sleepTarget(g)==Q*kSecond); // too short for an extra boot
 g.nowUs=(Q-20)*kSecond;assert(sleepTarget(g)==Q*kSecond);
 g.nowUs=(Q-120)*kSecond+5000000u;g.renderedEpoch=g.nowUs/kSecond;
 assert(sleepTarget(g)==(Q-60)*kSecond); // never skip a minute
}
int main(){optInAndAlignment();publication();noCatchupAndClock();verifyAndRetention();sleepTargetSafety();
 std::cout<<"PASS daily PPG quarter prewake, exact publication, late skip, raw R expiry, RTC and sleep gates\n";
}
