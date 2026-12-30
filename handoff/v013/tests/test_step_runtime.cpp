#include <cassert>
#include <cstring>
#include <cstdio>
#include <cmath>
#include "step_runtime.hpp"
#include "step_schedule.hpp"
uint32_t mockMs=0;MockWire Wire;
struct FakeBus {
 uint8_t reg[256]{};unsigned writes=0,reads=0;bool ack=true,both=false,failWrite=false,failReads=false;
 int16_t x=0,y=0,z=1000;
 FakeBus(){reg[0]=0x12;reg[3]=0x80;reg[0x7c]=3;reg[0x7d]=0;reg[0x40]=0xa8;reg[0x41]=2;}
 bool begin(){return true;}
 bool read(uint8_t a,uint8_t r,uint8_t* b,size_t n){
  ++reads;if(!ack||failReads||(a!=0x18&&!(both&&a==0x19)))return false;
  if(r==0x12&&n==6){int16_t v[3]={x,y,z};for(unsigned i=0;i<3;++i){const int16_t raw=int16_t(int32_t(v[i])*8192/1000);b[2*i]=uint8_t(raw);b[2*i+1]=uint8_t(uint16_t(raw)>>8);}return true;}
  memcpy(b,reg+r,n);return true;
 }
 bool write(uint8_t a,uint8_t r,uint8_t v){++writes;assert(a==0x18);assert(r==0x7c||r==0x7d||r==0x40||r==0x41);if(failWrite)return false;reg[r]=v;return true;}
};
using lab::BasicStepRuntime;
const uint64_t day=1798600000ULL;
static void tick(FakeBus& b,BasicStepRuntime<FakeBus>& s,unsigned n,bool walk=false){for(unsigned i=0;i<n;++i){mockMs+=40;b.z=walk?int16_t(1000+260*sin(6.283185307*(i%14)/14.0)):1000;s.tick(day,mockMs);}}
int main(){
 FakeBus b;lab::StepPowerJournal power{};BasicStepRuntime<FakeBus> r(b,&power);
 assert(!r.known()&&!r.awakeRequired()&&!b.writes);assert(r.probe()&&r.addr()==0x18&&!b.writes);
 assert(!r.start(0)&&!b.writes);assert(r.start(day)&&power.magic&&r.running());
 tick(b,r,50);assert(!r.known());tick(b,r,40);assert(r.known()&&r.count()==0&&r.view().partialOnly);
 tick(b,r,500,true);assert(r.count()>20&&r.count()<40);printf("periodic 20s replay %u steps\n",r.count());
 // Health and pedometer own independent leases; one cannot stop the other.
 assert(r.motionStart());int16_t x,y,z;uint32_t at;assert(r.motionRead(x,y,z,at));assert(at==mockMs);
 const auto writes=b.writes;assert(r.stop()&&r.awakeRequired()&&b.writes==writes);assert(r.motionStop()&&!r.awakeRequired());assert(!power.magic&&b.reg[0x40]==0xa8&&b.reg[0x41]==2&&b.reg[0x7d]==0&&b.reg[0x7c]==3);
 const auto count=r.count();const auto j=r.journal(day);BasicStepRuntime<FakeBus> reboot(b,&power);reboot.restore(j,true,day+1);assert(reboot.known()&&reboot.count()==count);reboot.tick(day+86400,mockMs);assert(!reboot.known()&&reboot.count()==0);
 // Invalid checksum/untrusted clock never turn a stale count into a current value.
 auto broken=j;broken.count++;BasicStepRuntime<FakeBus> cold(b);cold.restore(broken,true,day);assert(!cold.known());cold.restore(j,false,day);assert(!cold.known());
 // Timed stop and no sensor access after stop except explicit calls.
 assert(reboot.start(day));tick(b,reboot,1510);assert(!reboot.running()&&!reboot.awakeRequired()&&!power.magic);
 const auto reads=b.reads;tick(b,reboot,100);assert(reads==b.reads);
 // Snapshot recovery after unexpected warm reset.
 assert(reboot.motionStart()&&power.magic);BasicStepRuntime<FakeBus> warm(b,&power);assert(warm.recoverPower(true));assert(!power.magic&&b.reg[0x7d]==0&&b.reg[0x40]==0xa8);
 // Reject conflicting matches / wrong silicon without a single write.
 FakeBus d;d.both=true;BasicStepRuntime<FakeBus> dual(d);assert(!dual.start(day)&&!d.writes);d.both=false;d.reg[0]=0x13;assert(!dual.start(day)&&!d.writes);
 // Failure to confirm shutdown must prevent sleep; explicit retries restore.
 FakeBus f;lab::StepPowerJournal pf{};BasicStepRuntime<FakeBus> unsafe(f,&pf);assert(unsafe.start(day));f.failWrite=true;assert(!unsafe.stop()&&unsafe.unsafe()&&!unsafe.preSleep()&&pf.magic);f.failWrite=false;assert(unsafe.stop()&&!unsafe.unsafe()&&!pf.magic);
 // No data / prolonged unavailable sensor rejects and restores exactly.
 FakeBus n;BasicStepRuntime<FakeBus> absent(n);assert(absent.start(day));n.reg[3]=0;tick(n,absent,30);assert(!absent.running()&&!absent.known()&&!absent.awakeRequired());
 // Background authorization requires a verified manual session. Schedule
 // persists only under trusted RTC; attempts cannot repeat inside a minute.
 lab::StepSchedule schedule;assert(!schedule.enabled());
 assert(!schedule.choose(lab::StepMode::Every5,false,day));assert(reboot.manualVerified());
 assert(schedule.choose(lab::StepMode::Every5,reboot.manualVerified(),day));
 assert(schedule.due(day));schedule.attempted(day);assert(!schedule.due(day+60)&&schedule.due(day+300));
 auto sj=schedule.journal();lab::StepSchedule retained;retained.restore(sj,true,day+120);assert(retained.enabled()&&!retained.due(day+120));
 lab::StepSchedule untrusted;untrusted.restore(sj,false,day+120);assert(!untrusted.enabled());sj.checked^=1;retained.restore(sj,true,day);assert(!retained.enabled());
 // True 8-second raw burst, then stop, restore and no reads until next window.
 FakeBus ecoBus;lab::StepPowerJournal pe{};BasicStepRuntime<FakeBus> eco(ecoBus,&pe);
 assert(eco.start(day,8000,true)&&eco.backgroundRunning());tick(ecoBus,eco,199,true);assert(eco.running()&&eco.known());tick(ecoBus,eco,2,true);assert(!eco.running()&&!eco.awakeRequired()&&!pe.magic);
 const unsigned idleReads=ecoBus.reads;tick(ecoBus,eco,200);assert(ecoBus.reads==idleReads);
 // Explicit continuous mode remains awake/sampling beyond the manual 60s
 // boundary, but user stop releases the hardware and permits deep sleep.
 assert(eco.start(day,0,true));tick(ecoBus,eco,1600,true);assert(eco.running()&&eco.backgroundRunning()&&eco.awakeRequired()&&eco.count()>100);
 assert(eco.stop()&&!eco.awakeRequired()&&!pe.magic&&eco.preSleep());
 assert(!eco.manualVerified()); // automatic bursts never authorize themselves
 assert(schedule.choose(lab::StepMode::Every5Unknown,true,day)&&schedule.permitsUnknown()&&schedule.minutes()==5);assert(schedule.choose(lab::StepMode::Every15Unknown,true,day)&&schedule.permitsUnknown()&&schedule.minutes()==15);assert(schedule.choose(lab::StepMode::Continuous,true,day)&&!schedule.permitsUnknown());assert(schedule.due(day));schedule.attempted(day);assert(schedule.due(day));schedule.off();assert(!schedule.due(day));
 puts("PASS explicit RTC background modes, interval/continuous, bounded burst, untrusted reset, no background self-authorization");
 printf("PASS BMA422 ID-only gate, data ready, zero/unknown, cadence, shared motion, journal, cross-day, bounded stop, warm recovery and fault latch\n");
}
