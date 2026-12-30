#pragma once
#include <Arduino.h>
#include <initializer_list>
#include "sensor_i2c.hpp"
#include "bma_hw_probe.hpp"
#include "step_estimator.hpp"
#include "ui/mite_inspired/mite_ui.hpp"
namespace lab {
struct StepPowerJournal {uint32_t magic,bytes,checksum;};
inline uint32_t stepPowerChecksum(uint32_t bytes){return (bytes^0x974bd3a1u)*0x45d9f3bu;}
// Session-only aggregated timing and rejection diagnostics; no raw XYZ or timestamps emitted.
struct StepDiagnostics {uint32_t duration=0,setupMs=0,polls=0,notReady=0,busErrors=0,invalid=0,good=0,firstDelay=0,maxGap=0,gaps80=0,gaps160=0,sessionCredits=0; aos_step_stats_t detector{};uint32_t pending=0;};
struct StepJournal {uint32_t magic,day,count,stamp,checksum;};
inline uint32_t stepDay(uint64_t t){return t>=1700000000ULL&&t<4102444800ULL?uint32_t((t+8*3600)/86400):0;}
inline uint32_t stepChecksum(const StepJournal& r){uint32_t h=2166136261u;for(uint32_t v:{r.day,r.count,r.stamp})for(unsigned i=0;i<4;++i){h^=uint8_t(v>>(8*i));h*=16777619u;}return h;}
// Only model-specific raw registers; no feature firmware, reset, FIFO, IRQ or
// guessed pin writes. One synchronous owner, bus already shared with MAX30102.
template<class Bus> class BasicStepRuntime {
 Bus& bus_; StepPowerJournal* power_; StepEstimator gate_; StepDiagnostics diag_{}; uint32_t earlyCredits_=0; uint8_t addr_=0,oldPwr_=0,oldConf_=0,oldRange_=0,oldAps_=0;
 bool prepared_=false,unsafe_=false,running_=false,motion_=false,valid_=false,experimentValid_=false,sampleValid_=false,failed_=false,background_=false,manualVerified_=false;
 uint32_t started_=0,lastTry_=0,lastGood_=0,stamp_=0,day_=0,count_=0,experimentCount_=0,validSamples_=0,durationMs_=60000;
 int16_t x_=0,y_=0,z_=0;
 bool read(uint8_t r,uint8_t& v){return bus_.read(addr_,r,&v,1);}
 bool put(uint8_t r,uint8_t v){if(!bus_.write(addr_,r,v))return false;delay(2);uint8_t c=0;return read(r,c)&&c==v;}
 bool restoreRegisters(){
  if(!prepared_)return !unsafe_;
  // Restore only our saved bytes; sensor power/config/APS, no other device writes.
  bool ok=put(0x7d,uint8_t(oldPwr_&~4));
  ok=put(0x40,oldConf_)&&ok;ok=put(0x41,oldRange_)&&ok;
  ok=put(0x7d,oldPwr_)&&ok;ok=put(0x7c,oldAps_)&&ok;
  prepared_=!ok;unsafe_=!ok;sampleValid_=false;if(ok&&power_)power_->magic=0;return ok;
 }
 bool prepare(){
  if(prepared_)return !unsafe_;
  if(unsafe_||!probe())return false;
  if(!read(0x7c,oldAps_)||!read(0x7d,oldPwr_)||!read(0x40,oldConf_)||!read(0x41,oldRange_))return false;
  if(power_){const uint32_t v=uint32_t(oldPwr_)|(uint32_t(oldConf_)<<8)|(uint32_t(oldRange_)<<16)|(uint32_t(oldAps_)<<24);power_->magic=0;power_->bytes=v;power_->checksum=stepPowerChecksum(v)^addr_;power_->magic=0x42504100u|addr_;}
  prepared_=true;
  // Temporarily disable advanced power save while setting accel configuration.
  // 0x26: 25 Hz, normal AVG4, CIC low power; 12-bit +/-4g.
  const bool ok=put(0x7c,uint8_t(oldAps_&~1))&&put(0x7d,uint8_t(oldPwr_&~4))&&put(0x40,0x26)&&put(0x41,uint8_t((oldRange_&~3)|1))&&put(0x7d,uint8_t(oldPwr_|4))&&put(0x7c,oldAps_);
  if(!ok){restoreRegisters();return false;}
  sampleValid_=false;lastTry_=millis()-6;lastGood_=millis();return true;
 }
 static int16_t decode(uint8_t lo,uint8_t hi){const uint16_t v=uint16_t(lo)|(uint16_t(hi)<<8);const int32_t signedV=(v&0x8000)?int32_t(v)-65536:int32_t(v);return int16_t(signedV*1000/8192);}
 bool acquire(uint32_t now){
  if(!prepared_||unsafe_)return false;
  // At a 40ms ODR, a check at 35ms can be early; the previous code
  // waited another 35ms after *any* check, losing nearly every other sample.
  // After a successful read wait 27ms; if DRDY is still false, retry at
  // the next existing awake-loop opportunity >=6ms, never synthesize data.
  if(uint32_t(now-lastTry_)<6)return false;
  if(sampleValid_&&uint32_t(now-lastGood_)<27)return false;
  lastTry_=now;uint8_t id=0,status=0,v[6]{};if(running_)++diag_.polls;
  if(!read(0x03,status)){if(running_)++diag_.busErrors;sampleValid_=false;return false;}
  if(!(status&0x80)){if(running_)++diag_.notReady;return false;}
  if(!read(0,id)||id!=0x12||!bus_.read(addr_,0x12,v,6)){if(running_)++diag_.busErrors;sampleValid_=false;return false;}
  x_=decode(v[0],v[1]);y_=decode(v[2],v[3]);z_=decode(v[4],v[5]);
  if(abs(x_)>=3950||abs(y_)>=3950||abs(z_)>=3950){if(running_)++diag_.invalid;sampleValid_=false;return false;}
  const int32_t m2=int32_t(x_)*x_+int32_t(y_)*y_+int32_t(z_)*z_;
  if(m2<90000||m2>12250000){if(running_)++diag_.invalid;sampleValid_=false;return false;}
  lastGood_=stamp_=now;sampleValid_=true;return true;
 }
 void markValid(bool v){if(experimental())experimentValid_=v;else valid_=v;}
 void commitCredits(uint32_t n){auto& count=experimental()?experimentCount_:count_;if(n&&count<=999999-n){count+=n;diag_.sessionCredits+=n;}}
 void ensureDay(uint64_t epoch){const uint32_t d=stepDay(epoch);if(day_!=d){day_=d;count_=experimentCount_=0;valid_=experimentValid_=false;validSamples_=earlyCredits_=0;gate_.reset();}}
 public:
 explicit BasicStepRuntime(Bus& bus,StepPowerJournal* power=nullptr):bus_(bus),power_(power){}
 bool recoverPower(bool trusted){
  if(!power_||!power_->magic)return true;
  if(!trusted){power_->magic=0;return true;}
  const uint32_t bytes=power_->bytes,magic=power_->magic;const uint8_t a=uint8_t(magic);
  if((magic&0xffffff00u)!=0x42504100u||(a!=0x18&&a!=0x19)||power_->checksum!=(stepPowerChecksum(bytes)^a)){unsafe_=true;return false;}
  if(!probe()||addr_!=a){unsafe_=true;return false;}
  oldPwr_=uint8_t(bytes);oldConf_=uint8_t(bytes>>8);oldRange_=uint8_t(bytes>>16);oldAps_=uint8_t(bytes>>24);prepared_=true;
  return restoreRegisters();
 }
 bool probe(){
  if(prepared_)return !unsafe_;
  if(!bus_.begin())return false;
  uint8_t found=0;
  for(uint8_t a:{uint8_t(0x18),uint8_t(0x19)}){uint8_t id=0,again=0;if(bus_.read(a,0,&id,1)&&id==0x12&&bus_.read(a,0,&again,1)&&again==0x12){if(found)return false;found=a;}}
  addr_=found;return addr_!=0;
 }
 // Diagnostic does not change the sensor configuration or this owner's state.
 bmahwd::Snapshot hardwareProbe(){return bmahwd::inspect(bus_,!awakeRequired()&&!prepared_);}
 bool experimental()const{return gate_.experimental();}
 bool selectExperimental(bool v){if(awakeRequired()||prepared_)return false;gate_.selectExperimental(v);experimentCount_=0;experimentValid_=false;manualVerified_=false;return true;}
 uint8_t addr()const{return addr_;}
 bool running()const{return running_;} bool backgroundRunning()const{return running_&&background_;} bool manualVerified()const{return manualVerified_;} bool failed()const{return failed_;} bool unsafe() const{return unsafe_;}
 bool motionStart(){if(motion_)return !unsafe_;if(!prepare())return false;motion_=true;return true;}
 bool motionStop(){motion_=false;return running_?!unsafe_:restoreRegisters();}
 bool motionRead(int16_t& x,int16_t& y,int16_t& z,uint32_t& atMs){
  if(!motion_||unsafe_)return false;
  const uint32_t now=millis();if(!running_)acquire(now);
  if(!sampleValid_||uint32_t(now-stamp_)>100)return false;
  x=x_;y=y_;z=z_;atMs=stamp_;return true;
 }
 bool motionRead(int16_t& x,int16_t& y,int16_t& z){uint32_t at=0;return motionRead(x,y,z,at);}
 bool start(uint64_t epoch,uint32_t duration=60000,bool background=false){
  ensureDay(epoch);if(running_||unsafe_||!day_||(background&&experimental()))return false;
  const uint32_t setupStart=millis();if(!prepare()){failed_=true;return false;}
  if(experimental()){experimentCount_=0;experimentValid_=false;}
  failed_=false;running_=true;background_=background;durationMs_=duration;gate_.reset();diag_=StepDiagnostics{};diag_.setupMs=uint32_t(millis()-setupStart);earlyCredits_=0;validSamples_=0;started_=lastGood_=millis();return true;
 }
 bool stop(){
  const bool prove=running_&&!background_&&!experimental()&&validSamples_>=80&&!failed_;
  if(running_){diag_.duration=uint32_t(millis()-started_);diag_.detector=gate_.stats();diag_.pending=gate_.pending();
    // A short segment with real periodicity-confirmed peaks can validate a
    // nonzero count; stationary zero still needs 80 consecutive samples.
    if(!failed_&&validSamples_>=60&&earlyCredits_){markValid(true);commitCredits(earlyCredits_);}earlyCredits_=0;
  }
  running_=background_=false;gate_.reset();const bool ok=motion_?!unsafe_:restoreRegisters();if(ok&&prove&&!motion_)manualVerified_=true;return ok;
 }
 bool preSleep(){if(motion_||running_)return false;return restoreRegisters();}
 void tick(uint64_t epoch,uint32_t now){
  const uint32_t previous=day_;ensureDay(epoch);
  if(!running_)return;
  if(!day_||day_!=previous||(durationMs_&&uint32_t(now-started_)>=durationMs_)){stop();return;}
  const uint32_t prior=lastGood_;
  if(acquire(now)){
   const uint32_t gap=uint32_t(now-prior);
   if(!diag_.good)diag_.firstDelay=uint32_t(now-started_);
   else{if(gap>diag_.maxGap)diag_.maxGap=gap;if(gap>80)++diag_.gaps80;if(gap>160)++diag_.gaps160;}
   ++diag_.good;
   if(gap>160){validSamples_=0;earlyCredits_=0;}
   // A measured zero requires 80 contiguous good readings. Candidate credits
   // during startup remain pending until that quality gate, never discarded
   // solely because the algorithm qualified a few samples before the gate.
   if(validSamples_<80)++validSamples_;
   const unsigned added=gate_.sample(stamp_,x_,y_,z_);
   if(validSamples_>=80){markValid(true);commitCredits(earlyCredits_+added);earlyCredits_=0;}
   else earlyCredits_+=added;
  }else if(uint32_t(now-lastGood_)>1000){failed_=true;markValid(false);stop();}
 }
 StepDiagnostics diagnostics()const{auto d=diag_;if(running_){d.duration=uint32_t(millis()-started_);d.detector=gate_.stats();d.pending=gate_.pending();}return d;}
 bool awakeRequired()const{return running_||motion_||unsafe_;}
 bool known() const{return (experimental()?experimentValid_:valid_)&&!unsafe_&&!failed_;}
 uint32_t count()const{return experimental()?experimentCount_:count_;}
 StepJournal journal(uint64_t epoch)const{StepJournal j{0x53544550u,day_,count_,(valid_&&!unsafe_&&(experimental()||!failed_))?uint32_t(epoch):0,0};j.checksum=stepChecksum(j);return j;}
 void restore(const StepJournal& j,bool trusted,uint64_t now){
   ensureDay(now);if(trusted&&day_&&j.magic==0x53544550u&&j.day==day_&&j.checksum==stepChecksum(j)&&j.count<=999999&&j.stamp<=now&&stepDay(j.stamp)==day_){count_=j.count;valid_=true;}
 }
 watchy::mite::StepsView view()const{
  using namespace watchy::mite;StepsView v;v.stepsValid=v.stepsFresh=known();v.steps=count();v.stepRunning=running_;v.stepToggleAllowed=!unsafe_&&!running_;v.stopRequired=unsafe_;v.synthetic=false;v.partialOnly=true;
  v.phase=unsafe_||failed_?StepsPhase::Fault:running_?StepsPhase::Counting:known()?StepsPhase::Result:StepsPhase::Off;return v;
 }
};
using StepRuntime=BasicStepRuntime<SensorI2c>;
}
