#define WATCHY_PPG_D8B_LITE 1
#include "ppg_runtime.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using lab::ppg::Failure;
using lab::ppg::Purpose;
using lab::ppg::AdcChoice;
using watchy::mite::HealthPhase;
namespace {
struct Bus {
 uint8_t regs[256]{}; uint32_t count=0;
 bool stopFails=false,contact=true,ambient=false,overflow=false,flat=false,empty=false;
 double amp=350;
 bool begin(){regs[0xff]=0x15;return true;}
 bool write(uint8_t a,uint8_t r,uint8_t val){
  assert(a==0x57);if(stopFails&&r==9&&val==0x83)return false;regs[r]=val;return true;
 }
 bool read(uint8_t a,uint8_t r,uint8_t*b,size_t n){
  assert(a==0x57);
  if(r==0&&n==2){b[0]=ambient?0x20:0;b[1]=0;return true;}
  if(r==4&&n==3){b[0]=empty?0:1;b[1]=overflow?1:0;b[2]=0;return true;}
  if(r==7&&n==6){
   assert(regs[9]==3);
   double t=count++*.02, wave=flat?0:std::sin(2*3.141592653589793*1.25*t);
   uint32_t red=contact?uint32_t(70000+70000*.425*amp/90000*wave):100u;
   uint32_t ir=contact?uint32_t(90000+amp*wave):100u;
   auto put=[](uint8_t* b,uint32_t v){b[0]=v>>16;b[1]=v>>8;b[2]=v;};
   put(b,red);put(b+3,ir);return true;
  }
  assert(n==1);*b=regs[r];return true;
 }
 bool off()const{return (regs[9]&0x80)&&regs[12]==0&&regs[13]==0;}
};
struct Motion{
 Bus& bus;
 uint32_t now=0;bool started=false,move=false,missing=false,invalid=false,stopFails=false;
 unsigned stopped=0;
 bool motionStart(){started=true;return true;}
 bool motionStop(){++stopped;if(stopFails)return false;started=false;return true;}
 bool motionRead(int16_t&x,int16_t&y,int16_t&z,uint32_t&at){
  if(!started||missing)return false;
  x=invalid?5000:move?(now/20%2?100:-100):0;y=0;z=1000;at=now;return true;
 }
};
struct Rig{
 Bus b;Motion m{b};lab::PpgRetained r{};
 lab::PpgRuntime<Bus,Motion> p{b,m,r};
 bool start(){return p.start(0,true,false,AdcChoice::Auto,Purpose::WristBackground);}
 void run(uint32_t begin=20,uint32_t end=14000){
  for(uint32_t now=begin;now<=end;now+=20){m.now=now;p.poll(now,true);}
 }
 void stopped(){assert(b.off()&&!m.started&&!p.awakeRequired()&&r.armed==0);}
};
}
int main(){
 // Actual background entry, fixed register readback and real D8B-lite
 // pipeline under deterministic acquisition. No hardware activity after
 // computation starts and no clinical SpO2 output.
 Rig q;assert(q.start());
 assert(q.b.regs[0x0a]==0x0b&&q.b.regs[8]==0x40&&q.b.regs[12]==0x18&&q.b.regs[13]==0x18);
 q.run();q.stopped();
 const auto v=q.p.view();const auto d=q.p.diagnostics();
 std::printf("D8B-lite quiet accepted=%u aligned=%u reason=%u HR=%u R=%u ref=%u\n",d.accepted,d.d8bAligned,d.d8bReason,v.bpm,v.ratioMilli,v.spo2ReferencePct);
 assert(d.accepted==500&&d.d8bAligned>=480&&v.heartRateValid&&std::abs(int(v.bpm)-75)<=10&&!v.spo2Valid);
 // The old instantaneous delta gate would reject this entire moving
 // window. The new branch captures valid optical samples throughout.
 Rig moving;moving.m.move=true;assert(moving.start());moving.run();moving.stopped();
 const auto dm=moving.p.diagnostics();const auto vm=moving.p.view();
 std::printf("D8B-lite moving accepted=%u aligned=%u reason=%u HR=%u\n",dm.accepted,dm.d8bAligned,dm.d8bReason,vm.bpm);
 assert(dm.accepted==500&&dm.d8bAligned>=480&&!dm.irQuiet&&!vm.ratioMilli&&!vm.spo2ReferencePct&&!vm.spo2Valid);
 // Missing motion, physically impossible input, lost optical contact,
 // saturated/empty FIFO, ambient flags and stop failures fail closed.
 for(int i=0;i<6;i++){
  Rig f;assert(f.start());f.run(20,3000);
  if(i==0)f.m.missing=true;
  if(i==1)f.m.invalid=true;
  if(i==2)f.b.contact=false;
  if(i==3)f.b.overflow=true;
  if(i==4)f.b.ambient=true;
  if(i==5)f.b.empty=true;
  f.run(3020,14000);f.stopped();
  assert(!f.p.view().heartRateValid&&!f.p.view().spo2Valid&&!f.p.view().spo2ReferencePct&&f.p.failure()!=Failure::None&&f.p.diagnostics().d8bAligned==0);
 }
 Rig opticalStop;assert(opticalStop.start());opticalStop.run(20,4000);opticalStop.b.stopFails=true;
 opticalStop.run(4020,14000);assert(opticalStop.p.awakeRequired()&&opticalStop.p.view().stopRequired&&!opticalStop.p.view().heartRateValid&&opticalStop.p.diagnostics().d8bAligned==0);
 opticalStop.b.stopFails=false;opticalStop.p.cancel(14001);opticalStop.stopped();
 Rig motionStop;assert(motionStop.start());motionStop.run(20,4000);motionStop.m.stopFails=true;
 motionStop.run(4020,14000);assert(motionStop.b.off()&&motionStop.p.awakeRequired()&&!motionStop.p.view().heartRateValid&&motionStop.p.diagnostics().d8bAligned==0);
 motionStop.m.stopFails=false;motionStop.p.cancel(14001);motionStop.stopped();
 Rig cancelled;assert(cancelled.start());cancelled.run(20,4000);cancelled.p.cancel(4001);cancelled.stopped();assert(!cancelled.p.view().heartRateValid);
 Rig flat;flat.b.flat=true;assert(flat.start());flat.run();flat.stopped();assert(!flat.p.view().heartRateValid&&!flat.p.view().spo2ReferencePct);
 // Strict fingertip path remains unchanged even in the D8B-lite build.
 Rig finger;finger.b.amp=2100;assert(finger.p.start(0,true,true,AdcChoice::Auto,Purpose::Finger));finger.run();finger.stopped();
 const auto fv=finger.p.view();
 assert(fv.heartRateValid&&fv.ratioMilli>=406&&fv.ratioMilli<=440&&!fv.spo2Valid&&fv.spo2ReferencePct&&finger.p.diagnostics().d8bAligned==0);
 std::printf("D8B-lite runtime PASS; runtime object %zu bytes; static student %zu bytes\n",sizeof(q.p),sizeof(lab::d8blite::StudentWorkspace));
}
