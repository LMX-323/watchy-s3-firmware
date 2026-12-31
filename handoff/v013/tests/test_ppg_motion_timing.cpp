#include "step_runtime.hpp"
#include "ppg_runtime.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#ifdef PPG_BASELINE_COMPARE
#include "old_ppg_runtime.hpp"
#endif
uint32_t mockMs=0;MockWire Wire;
using lab::ppg::Failure;using lab::ppg::TimingDetail;
namespace {
struct CombinedBus{
 uint8_t bma[256]{},max[256]{};
 uint32_t begun=0,consumed=0,lastAccelSlot=0,bmaPhase=0;
 unsigned maxRead=0,fifoReads=0,accelReads=0,writes=0;
 bool noContact=false,noOptical=false,missingAccel=false,badPointer=false,overflow=false,full=false,failStatus=false,failPointer=false,failFifo=false,failSecondFifo=false;
 uint8_t status=0;int motion=0;
 CombinedBus(){bma[0]=0x12;bma[0x7c]=3;bma[0x7d]=0;bma[0x40]=0xa8;bma[0x41]=2;max[0xff]=0x15;}
 bool begin(){return true;}
 uint32_t produced()const{return noOptical?consumed:uint32_t(mockMs-begun)/20;}
 uint32_t accelSlot()const{return uint32_t(mockMs+bmaPhase)/40;}
 bool read(uint8_t a,uint8_t r,uint8_t* out,size_t n){
  assert(n<=24);
  if(a==0x19)return false;
  if(a==0x18){
   if(missingAccel&&r==3)return false;
   if(r==3&&n==1){*out=accelSlot()>lastAccelSlot?0x80:0;return true;}
   if(r==0x12&&n==6){
    assert(accelSlot()>lastAccelSlot);lastAccelSlot=accelSlot();++accelReads;
    int v[3]={0,0,1000};
    if(motion==1)v[0]=lastAccelSlot%2?75:-75; // L1 delta, gravity magnitude valid
    if(motion==2)v[2]=1250;
    if(motion==3)v[0]=lastAccelSlot%2?20:-20; // only strict IR stillness fails
    for(unsigned i=0;i<3;++i){const int16_t raw=int16_t(v[i]*8192/1000);out[2*i]=uint8_t(raw);out[2*i+1]=uint8_t(uint16_t(raw)>>8);}return true;
   }
   memcpy(out,bma+r,n);return true;
  }
  assert(a==0x57);
  if(r==0&&n==2){if(failStatus)return false;out[0]=uint8_t(status|(full?0x80:0));out[1]=0;return true;}
  if(r==4&&n==3){
   if(failPointer)return false;
   out[0]=badPointer?32:uint8_t(produced()&31);out[1]=(overflow||produced()-consumed>=32)?1:0;out[2]=uint8_t(consumed&31);
   return true;
  }
  if(r==7){
   if(failFifo||(failSecondFifo&&maxRead==24&&n<24))return false;
   assert(max[9]==3&&n%6==0);++fifoReads;maxRead=std::max(maxRead,unsigned(n));assert(produced()-consumed>=n/6);
   for(size_t i=0;i<n/6;++i){const double t=(consumed++)/50.0,w=std::sin(t*2*3.141592653589793*1.25);
    const uint32_t red=noContact?100:uint32_t(70000+1000*w),ir=noContact?100:uint32_t(90000+2100*w);
    auto pack=[&](size_t off,uint32_t v){out[off]=uint8_t(v>>16);out[off+1]=uint8_t(v>>8);out[off+2]=uint8_t(v);};
    pack(i*6,red);pack(i*6+3,ir);
   }
   return true;
  }
  memcpy(out,max+r,n);return true;
 }
 bool write(uint8_t a,uint8_t r,uint8_t v){
  ++writes;
  if(a==0x18){bma[r]=v;return true;}
  assert(a==0x57);max[r]=v;
  if(r==9&&v==3){begun=mockMs;consumed=0;}
  return true;
 }
 bool off()const{return (max[9]&0x80)&&max[12]==0&&max[13]==0&&bma[0x7d]==0&&bma[0x40]==0xa8&&bma[0x41]==2&&bma[0x7c]==3;}
};
using Step=lab::BasicStepRuntime<CombinedBus>;
using New=lab::PpgRuntime<CombinedBus,Step>;
struct Rig{
 CombinedBus bus;lab::StepPowerJournal power{};Step step{bus,&power};lab::PpgRetained retained{};New run{bus,step,retained};
 Rig(){mockMs=0;}
 void start(bool manual=true){assert(run.start(mockMs,true,manual));}
 void at(uint32_t t){mockMs=t;run.poll(mockMs,true);}
 void repeat(uint32_t end,uint32_t interval){for(uint32_t t=mockMs+interval;t<=end&&run.active();t+=interval)at(t);}
 bool valid()const{return run.view().heartRateValid&&run.view().sampleFresh&&!run.view().spo2Valid;}
 void stopped(){assert(bus.off()&&!step.awakeRequired()&&!run.awakeRequired()&&!power.magic&&!retained.armed);}
};
void gateEquivalence(){
 watchy::health::MotionGate old;lab::ppg::MotionGate candidate;
 auto check=[&](watchy::health::AccelSample sample){
  assert(old.update(sample)==candidate.update(sample));
  for(int d:{-25,-20,0,20,60,80,81,120})if(int64_t(sample.atMs)+d>=0)assert(old.stableAt(sample.atMs+d)==candidate.stableAt(sample.atMs+d));
 };
 for(int i=0;i<8;++i)check({uint64_t(100+i*40),0,0,1000});
 check({420,91,0,1000});assert(candidate.issue()==lab::ppg::MotionIssue::Delta);
 check({460,0,0,1300});assert(candidate.issue()==lab::ppg::MotionIssue::Magnitude);
 check({530,0,0,1000});assert(candidate.issue()==lab::ppg::MotionIssue::Interval);
 check({570,0,0,1000});check({570,0,0,1000});assert(candidate.issue()==lab::ppg::MotionIssue::Clock);
 check({610,4001,0,1000});assert(candidate.issue()==lab::ppg::MotionIssue::Implausible);
 uint32_t rng=73;uint64_t t=1000;
 for(unsigned j=0;j<4000;++j){
  rng=rng*1664525u+1013904223u;t+=rng%96;
  const int16_t x=int16_t(int((rng>>16)%301)-150),y=int16_t(int((rng>>8)%201)-100),z=int16_t(900+int(rng%201));
  check({t,x,y,z});
  if(j%37==0){old.reset();candidate.reset();}
 }
 puts("PASS exact original MotionGate limits/state (4000 deterministic samples plus boundary/fault vectors)");
}
void cadence(){
 for(unsigned phase=0;phase<40;phase+=5){
  Rig x;x.bus.bmaPhase=phase;x.start();x.repeat(16000,18);
  assert(x.valid()&&x.run.diagnostics().longest==500&&x.run.diagnostics().maxMotionGap<=60);
  assert(x.bus.maxRead<=24);x.stopped();
 }
#ifdef PPG_BASELINE_COMPARE
 {
  mockMs=0;CombinedBus b;lab::StepPowerJournal power{};Step s(b,&power);oldlab::PpgRetained p{};
  oldlab::PpgRuntime<CombinedBus,Step> baseline(b,s,p);assert(baseline.start(0,true,true));
  for(unsigned t=18;t<=20020&&baseline.active();t+=18){mockMs=t;baseline.poll(mockMs,true);}
  assert(!baseline.view().heartRateValid&&baseline.diagnostics().longest<500&&!baseline.awakeRequired()&&b.off());
  printf("PASS actual baseline 20ms-gated motion servicing fails 18ms-loop fixture (longest=%u); new independent service passes 8 BMA phases\n",unsigned(baseline.diagnostics().longest));
 }
#endif
 // One actual 100ms stall: must reset a live window and drain backlog in bounded reads.
 Rig stall;stall.start();stall.repeat(4500,5);assert(stall.run.diagnostics().longest>80);stall.at(4600);
 assert(stall.run.diagnostics().motionGapObserved>0&&stall.run.diagnostics().resetMotion>0&&stall.run.diagnostics().fifoCatchup>0&&stall.bus.maxRead<=24);
 assert(!stall.valid()&&stall.run.active());
 stall.repeat(20000,5);assert(stall.valid()&&stall.run.diagnostics().longest==500);stall.stopped();
 // Repeated real scheduling gaps cannot create a fictitious continuous window.
 Rig bad;bad.start();for(unsigned t=5;t<=20000&&bad.run.active();t+=((t%500)<5?100:5))bad.at(t);
 if(bad.run.active())bad.at(20000);
 assert(!bad.valid()&&bad.run.diagnostics().resetMotion>0);bad.stopped();
 puts("PASS actual stalls: real >60ms gap resets window; 5/6-pair backlog drained in <=24B transactions, recovery requires new 500 pairs; repeated gaps reject");
}
void timingCases(){
 for(int i=0;i<10;++i){
  Rig x;x.start();TimingDetail want=TimingDetail::None;
  if(i==0){x.at(20);x.at(160);want=TimingDetail::PollLate;}
  else if(i==1){x.bus.status=0x20;x.at(20);want=TimingDetail::Ambient;}
  else if(i==2){x.bus.status=1;x.at(20);want=TimingDetail::PowerReady;}
  else if(i==3){x.bus.overflow=true;x.at(20);want=TimingDetail::Overflow;}
  else if(i==4){x.bus.badPointer=true;x.at(20);want=TimingDetail::Pointer;}
  else if(i==5){x.bus.full=true;x.at(10);want=TimingDetail::FullAmbiguous;}
  else if(i==6){x.at(150);want=TimingDetail::Backlog;}
  else if(i==7){x.bus.noOptical=true;x.repeat(140,10);want=TimingDetail::NoData;}
  else if(i==8){x.bus.failPointer=true;x.at(20);want=TimingDetail::PointerRead;}
  else {x.bus.failFifo=true;x.at(20);want=TimingDetail::FifoRead;}
  assert(x.run.diagnostics().timing==want&&!x.valid());x.stopped();
 }
 puts("PASS timing detail: late poll, ambient, POR, overflow, bad pointer, full ambiguity, backlog, no data, pointer/FIFO I/O");
}
void strictRejections(){
 for(int i=0;i<4;++i){
  Rig x;if(i==0)x.bus.noContact=true;if(i==1)x.bus.motion=1;if(i==2)x.bus.motion=2;if(i==3)x.bus.missingAccel=true;
  x.start();x.repeat(20000,5);assert(!x.valid());x.stopped();
  if(i==0)assert(x.run.diagnostics().lowRed>0&&x.run.diagnostics().lowIr>0);
  if(i==1)assert(x.run.diagnostics().motionDelta>0);
  if(i==2)assert(x.run.diagnostics().motionMagnitude>0);
  if(i==3)assert(x.run.diagnostics().motionReadFailure>0);
 }
 puts("PASS direct real-owner contact/magnitude/delta/missing-data rejection, bounded timeout and verified restore");
}
void frameDeferral(){
 Rig manual;manual.start();
 assert(manual.run.frameAllowed(0)&&manual.run.frameAllowed(1000)&&!manual.run.frameAllowed(1500));
 manual.run.frameSubmitted();assert(!manual.run.frameAllowed(100)&&!manual.run.frameAllowed(4000));
 manual.repeat(4000,5);assert(manual.run.active());manual.run.cancel(mockMs);assert(manual.run.frameAllowed(mockMs));manual.stopped();
 Rig background;background.start(false);assert(!background.run.frameAllowed(0)&&!background.run.frameAllowed(1000));background.run.cancel(20);assert(background.run.frameAllowed(20));background.stopped();
 puts("PASS one manual warming frame, no new intermediate/background frame and immediate terminal/cancel eligibility");
}
}
#ifdef WATCHY_PPG_CAPTURE
void offlineMotionCapture(){
 using namespace lab::ppgcap;
 Rig x;assert(x.run.capture().armOffline(Label::Wrist,0,true,true));
 x.run.captureService(0,false);x.start();
 for(unsigned t=5;t<=16000&&x.run.active();t+=5){
  x.run.captureService(t,false);x.at(t);x.run.captureService(t,false);
 }
 auto& c=x.run.capture();assert(x.valid()&&c.state()==State::Ready&&c.meta().shutdownVerified);x.stopped();
 const auto& m=c.motionMeta();
 assert(m.count==x.run.diagnostics().motionSamples&&m.count>250&&m.count<350&&m.duplicate>0&&!m.truncated);
 assert(c.beginExport(mockMs,true,true)&&c.beginMotionExport(mockMs,true,true));
 MotionRow r{},prev{};for(unsigned i=0;i<m.count;++i){
  assert(c.motionRow(uint16_t(i),r,mockMs,true,true));
  assert(r.x==0&&r.y==0&&r.z>=995&&r.z<=1005);
  if(i)assert(r.sampleMs>prev.sampleMs&&r.pollMs>=prev.pollMs);
  prev=r;
 }
 c.service(mockMs+1,false);assert(c.state()==State::Off&&c.motionMeta().count==0);
 puts("PASS offline motion: actual unique 25Hz BMA owner samples with relative observed clock, cached duplicates excluded, terminal export then detach wipe");
}
void partialFifoCapture(){
 using namespace lab::ppgcap;
 Rig x;assert(x.run.capture().arm(Label::Wrist,0,true,true));x.start();x.repeat(4500,5);
 const auto before=x.run.capture().meta().count;
 x.bus.failSecondFifo=true;x.at(4600);
 assert(!x.run.active()&&x.run.failure()==Failure::Driver&&x.run.capture().state()==State::Ready);x.stopped();
 auto& cap=x.run.capture();assert(cap.meta().count==before+4&&cap.meta().shutdownVerified);
 assert(cap.beginExport(mockMs,true,true));
 for(unsigned i=0;i<4;++i){Row r{};assert(cap.row(uint16_t(before+i),r,mockMs,true,true));
  assert(r.batchIndex==i&&r.batchSize>=5&&!(r.flags&BatchComplete)&&!(r.flags&Admitted));}
 puts("PASS diagnostic preserves successfully read partial FIFO batch, marks incomplete, no admission; verified stop");
}
#endif
int main(){gateEquivalence();cadence();timingCases();strictRejections();frameDeferral();
#ifdef WATCHY_PPG_CAPTURE
 partialFifoCapture();offlineMotionCapture();
#endif
}
