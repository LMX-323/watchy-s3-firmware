#include "../timing_runtime.hpp"
#include <cassert>
#include <cstdio>
#include <type_traits>
using namespace timing;
int main(){
 static_assert(std::is_trivial<Journal>::value,"RTC journal must remain trivial");
 constexpr uint64_t E=1767225600;Runtime t;
 t.restore(Journal{},false,E,0);assert(t.remaining()==300&&t.alarmMinute()==420);
 assert(t.press(1,E,28800)&&t.page()==Page::Countdown);t.press(8,E,28800);assert(t.preset()==240);
 t.press(1,E,28800);t.tick(E+30,30000);assert(t.remaining()==210);
 t.press(1,E+30,28800);t.tick(E+40,40000);assert(t.remaining()==210);t.press(1,E+40,28800);
 t.tick(E+50,50000);assert(t.remaining()==200);
 auto j=t.journal();Runtime w;w.restore(j,true,E+100,0);assert(w.remaining()==150&&w.running());
 w.tick(E+250,150000);assert(w.remaining()==0&&w.event()==Event::Countdown&&!w.running());
 Runtime e;e.restore(w.journal(),true,E+251,0);assert(e.event()==Event::Countdown&&e.notificationPending());e.markNotification();assert(!e.notificationPending());Runtime acknowledged;acknowledged.restore(e.journal(),true,E+252,0);assert(!acknowledged.notificationPending()&&acknowledged.event()==Event::Countdown);e.press(1,E+251,28800);assert(e.event()==Event::Countdown);e.acknowledge();assert(e.event()==Event::None);
 j.crc^=1;Runtime bad;bad.restore(j,true,E+100,0);assert(!bad.running()&&bad.remaining()==300);
 Runtime sw;sw.restore(Journal{},false,E,0);sw.press(8,E,28800);sw.press(1,E,28800);sw.press(1,E,28800);
 assert(sw.page()==Page::Stopwatch&&sw.watching());sw.tick(E+1,1500);assert(sw.elapsed()==1);
 sw.press(1,E+1,28800);sw.tick(E+3,3500);assert(sw.elapsed()==1);
 sw.press(1,E+3,28800);sw.tick(E+4,4000);assert(sw.elapsed()==2);sw.press(1,E+4,28800);sw.press(4,E+4,28800);assert(sw.elapsed()==0);
 Runtime a;const auto midnight=E+16*3600; // next local midnight UTC+8
 a.restore(Journal{},false,midnight+7*3600-5,0);a.press(4,midnight,28800);a.press(1,midnight,28800);
 assert(a.page()==Page::Alarm);a.press(1,midnight+7*3600-5,28800);assert(a.armed()&&a.alarmTarget()==midnight+7*3600);
 Runtime awake;awake.restore(a.journal(),true,midnight+7*3600+2,0);assert(awake.event()==Event::Alarm&&!awake.armed());auto e2=awake.journal();Runtime still;still.restore(e2,true,midnight+7*3600+60,0);assert(still.event()==Event::Alarm);
 Runtime clock;clock.restore(a.journal(),true,midnight+7*3600-1,0);clock.tick(midnight+7*3600+100,20);assert(clock.event()==Event::None&&!clock.armed());
 Runtime wrap;wrap.restore(Journal{},false,E,0xfffffff0u);wrap.press(1,E,0);wrap.press(1,E,0);wrap.tick(E+1,984);assert(wrap.remaining()==299);
 Runtime old;old.restore(a.journal(),false,midnight+7*3600+2,0);assert(old.event()==Event::None&&!old.armed());
 std::puts("timing owner deep-sleep, monotonic, pause, alarm, corrupt/clock regressions OK");
}
