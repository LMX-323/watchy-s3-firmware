#include <cassert>
#include <cstring>
#include <cstdio>
#include <cmath>
#include "step_runtime.hpp"
#include "step_schedule.hpp"
uint32_t mockMs=0;MockWire Wire;
struct FakeBus {
 uint8_t reg[256]{};unsigned writes=0,reads=0;bool ack=true,both=false,failWrite=false,failReads=false,clocked=false;uint32_t sensorStart=0,consumed=0;
 int16_t x=0,y=0,z=1000;
 FakeBus(){reg[0]=0x12;reg[3]=0x80;reg[0x7c]=3;reg[0x7d]=0;reg[0x40]=0xa8;reg[0x41]=2;}
 bool begin(){return true;}
 bool read(uint8_t a,uint8_t r,uint8_t* b,size_t n){
  ++reads;if(!ack||failReads||(a!=0x18&&!(both&&a==0x19)))return false;
  if(clocked&&r==0x03&&n==1){*b=(uint32_t(mockMs-sensorStart)/40>consumed)?0x80:0;return true;}
  if(r==0x12&&n==6){if(clocked){const auto slot=uint32_t(mockMs-sensorStart)/40;assert(slot>consumed);consumed=slot;}int16_t v[3]={x,y,z};for(unsigned i=0;i<3;++i){const int16_t raw=int16_t(int32_t(v[i])*8192/1000);b[2*i]=uint8_t(raw);b[2*i+1]=uint8_t(uint16_t(raw)>>8);}return true;}
  memcpy(b,reg+r,n);return true;
 }
 bool write(uint8_t a,uint8_t r,uint8_t v){++writes;assert(a==0x18);assert(r==0x7c||r==0x7d||r==0x40||r==0x41);if(failWrite)return false;reg[r]=v;return true;}
};
using lab::BasicStepRuntime;
const uint64_t day=1798600000ULL;
static void tick(FakeBus& b,BasicStepRuntime<FakeBus>& s,unsigned n,bool walk=false){for(unsigned i=0;i<n;++i){mockMs+=40;b.z=walk?int16_t(1000+260*sin(6.283185307*(i%14)/14.0)):1000;s.tick(day,mockMs);}}
int main(){
 FakeBus b;lab::StepPowerJournal power{};BasicStepRuntime<FakeBus> r(b,&power);
 assert(!r.known()&&!r.awakeRequired()&&!b.writes);
 // Real owner: read-only diagnostic cannot validate or add a software step.
 {const auto h=r.hardwareProbe();assert(h.state==lab::bmahwd::State::Uninitialized&&h.snapshotObserved&&!h.rawObserved&&!r.known()&&r.count()==0&&!b.writes&&!power.magic);}
 b.reg[0x2a]=1;b.reg[0x1e]=55;
 {const auto h=r.hardwareProbe();assert(h.rawObserved&&h.rawSecond==55&&!r.known()&&r.count()==0&&!b.writes&&!power.magic);}
 assert(r.probe()&&r.addr()==0x18&&!b.writes);
 assert(!r.start(0)&&!b.writes);assert(r.start(day)&&power.magic&&r.running());
 {const auto before=b.reads;assert(r.hardwareProbe().state==lab::bmahwd::State::Busy&&b.reads==before);}

 tick(b,r,50);assert(!r.known());tick(b,r,40);assert(r.known()&&r.count()==0&&r.view().partialOnly);
 tick(b,r,500,true);assert(r.count()>20&&r.count()<40);printf("periodic 20s replay %u steps\n",r.count());
 // Health and pedometer own independent leases; one cannot stop the other.
 assert(r.motionStart());int16_t x,y,z;uint32_t at;assert(r.motionRead(x,y,z,at));assert(at==mockMs);
 {const auto before=b.reads;assert(r.hardwareProbe().state==lab::bmahwd::State::Busy&&b.reads==before);}

 const auto writes=b.writes;assert(r.stop()&&r.awakeRequired()&&b.writes==writes);
 {const auto before=b.reads;assert(r.hardwareProbe().state==lab::bmahwd::State::Busy&&b.reads==before);}
 assert(r.motionStop()&&!r.awakeRequired());assert(!power.magic&&b.reg[0x40]==0xa8&&b.reg[0x41]==2&&b.reg[0x7d]==0&&b.reg[0x7c]==3);
 {const auto beforeWrites=b.writes;const auto beforeCount=r.count();const auto h=r.hardwareProbe();assert(h.rawObserved&&r.count()==beforeCount&&r.known()&&b.writes==beforeWrites&&!power.magic);}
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
 // Realistic 25Hz DRDY model and 5ms awake loop: early status reads do
 // not defer the next attempt by 35ms. Check every start phase, stop log,
 // deliberate long gap and no duplicate sample.
 for(unsigned phase=0;phase<40;phase+=5){
   FakeBus paced;paced.clocked=true;paced.sensorStart=mockMs-phase;BasicStepRuntime<FakeBus> timing(paced);
   assert(timing.start(day));const uint32_t begin=mockMs;
   for(unsigned i=0;i<1200;++i){mockMs+=5;timing.tick(day,mockMs);}
   auto q=timing.diagnostics();assert(q.good>=148&&q.good<=151&&q.notReady>0&&q.maxGap<=50&&q.gaps160==0&&q.firstDelay<=50&&timing.known()&&timing.count()==0);
   assert(q.duration==mockMs-begin&&q.busErrors==0&&q.invalid==0);
   mockMs+=230;timing.tick(day,mockMs);q=timing.diagnostics();assert(q.gaps160==1&&q.maxGap>=230);
   assert(timing.stop());auto stopped=timing.diagnostics();assert(stopped.good==q.good&&stopped.gaps160==1&&stopped.sessionCredits==0);
 }
 // Upgrade invalidates old RTC count/schedule; no manual proof migrates.
 {FakeBus b;BasicStepRuntime<FakeBus> v(b);lab::StepSchedule policy;
  // Literal v1 checksum and valid timestamp: old estimator's record is rejected.
  lab::StepJournal old{0x53544550u,lab::stepDay(day),1234,uint32_t(day),0};
  uint32_t h=2166136261u;for(uint32_t x:{old.day,old.count,old.stamp})for(unsigned i=0;i<4;++i){h^=uint8_t(x>>(8*i));h*=16777619u;}old.checksum=h;
  v.restore(old,true,day);assert(!v.known()&&v.count()==0&&!v.manualVerified()&&!b.writes);
  const uint32_t mode=uint8_t(lab::StepMode::Continuous),minute=uint32_t(day/60);
  const lab::StepScheduleJournal oldSchedule{0x53534231u,mode,minute,((0x524713b1u^mode)*16777619u^minute)*16777619u};
  policy.restore(oldSchedule,true,day);assert(!policy.enabled()&&!policy.due(day));
  // Even a retagged v1 body cannot be accepted by v2's checksum.
  old.magic=lab::StepJournalMagic;v.restore(old,true,day);assert(!v.known()&&!v.count());
  auto retagged=oldSchedule;retagged.magic=lab::StepScheduleMagic;policy.restore(retagged,true,day);assert(!policy.enabled());
  assert(!policy.choose(lab::StepMode::Every5,v.manualVerified(),day));
  assert(v.start(day));tick(b,v,50);assert(v.stop()&&!v.manualVerified());
  assert(!policy.choose(lab::StepMode::Every5,v.manualVerified(),day));
  assert(v.start(day));tick(b,v,100);assert(v.stop()&&v.manualVerified()&&!v.awakeRequired()&&v.known()&&!v.count());
  assert(policy.choose(lab::StepMode::Every5,v.manualVerified(),day));
  assert(v.start(day));tick(b,v,500,true);assert(v.stop()&&v.known()&&v.count()>0);
  const auto manual=v.count();const auto baseline=v.journal(day);
  assert(baseline.magic==lab::StepJournalMagic&&baseline.count==manual);
  // Retain the same algorithm's observed count, never infer unobserved steps.
  assert(v.start(day,8000,true));tick(b,v,199,true);tick(b,v,2,true);
  assert(!v.running()&&!v.awakeRequired()&&v.count()>manual);
  const auto combined=v.journal(day);assert(combined.count==manual+v.diagnostics().sessionCredits);
  BasicStepRuntime<FakeBus> resumed(b);resumed.restore(combined,true,day);assert(resumed.known()&&resumed.count()==combined.count&&!resumed.manualVerified());
  lab::StepSchedule saved;saved.restore(policy.journal(),true,day);assert(saved.enabled()&&saved.mode()==lab::StepMode::Every5);
  assert(resumed.start(day));tick(b,resumed,100);assert(resumed.stop()&&resumed.count()==combined.count);
  resumed.tick(day+86400,mockMs);assert(!resumed.known()&&!resumed.count());
 }
 // A failed physical restoration or another owner cannot grant proof.
 {FakeBus f;BasicStepRuntime<FakeBus> v(f);assert(v.start(day));tick(f,v,100);f.failWrite=true;
  assert(!v.stop()&&!v.manualVerified()&&v.unsafe());f.failWrite=false;assert(v.stop()&&!v.manualVerified());}
 {FakeBus f;BasicStepRuntime<FakeBus> v(f);assert(v.start(day));tick(f,v,100);assert(v.motionStart());assert(v.stop()&&!v.manualVerified());assert(v.motionStop()&&!v.awakeRequired());}
 puts("PASS clocked 25Hz DRDY all 8 phases: 148-151/150 observations in six seconds; long-gap counted, no duplicate or phantom step");
 puts("PASS explicit RTC background modes, interval/continuous, bounded burst, untrusted reset, no background self-authorization");
 printf("PASS BMA422 ID-only gate, data ready, zero/unknown, cadence, shared motion, journal, cross-day, bounded stop, warm recovery and fault latch\n");
}
