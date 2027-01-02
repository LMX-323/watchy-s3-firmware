#include "ppg_runtime.hpp"
#ifdef PPG_SETTLING_COMPARE
#include "baseline_ppg_runtime.hpp"
#endif
#include <cassert>
#include <cmath>
#include <iostream>
#include <cstring>
using lab::ppg::Failure;using watchy::mite::HealthPhase;
namespace{
struct Bus{
 uint8_t reg[256]{};unsigned writes=0;uint32_t n=0;bool contact=true,ambient=false,overflow=false,empty=false,wrongId=false,failRead=false,failStop=false,flat=false,drift=false,weak=false,bothWeak=false,saturated=false,failGain=false,noise=false,breakContact=false,mismatch=false,weakPulse=false,oneWeakPulse=false,veryWeakPulse=false,highPulse=false,weakMismatch=false,weakAnti=false,weakNoise=false,irOnly=false,irUnstable=false;
 int settlingShape=0;double fixtureBpm=75,fixturePhase=0,fixtureAmp=1000,referenceRatio=0,referenceAmp=2100;
 bool begin(){reg[0xff]=wrongId?0:0x15;return true;}
 bool write(uint8_t a,uint8_t r,uint8_t v){assert(a==0x57);++writes;if((failStop&&r==9&&v==0x83)||(failGain&&r==0x0a&&v==0x23))return false;reg[r]=v;return true;}
 bool read(uint8_t a,uint8_t r,uint8_t*b,size_t size){
  assert(a==0x57);
  if(failRead&&r==0)return false;
  if(r==0&&size==2){b[0]=ambient?0x20:0;b[1]=0;return true;}
  if(r==4&&size==3){b[0]=empty?0:1;b[1]=overflow?1:0;b[2]=0;return true;}
  if(r==7&&size==6){
   assert(reg[9]==3);const auto index=n++;double t=index/50.0;double wave=flat?0:std::sin(t*2*3.141592653589793*1.25);
   uint32_t red=contact?uint32_t(70000+1000*wave+(drift?2000*t:0)):100;
   uint32_t ir=contact?uint32_t(90000+2100*wave):100;
   if(referenceRatio>0&&contact&&!flat){red=uint32_t(70000+referenceRatio*referenceAmp*70000/90000*wave);ir=uint32_t(90000+referenceAmp*wave);}
   if(weak||bothWeak){
     const double scale=reg[0x0a]==0x23?2.:1.;
     red=uint32_t(scale*(9000+100*wave));
     ir=uint32_t(scale*((bothWeak?9000:45000)+450*wave));
   }
   if(noise){red=uint32_t(70000+650*wave+1100*std::sin(2*3.141592653589793*20*t));
      ir=uint32_t(90000+800*wave+1200*std::cos(2*3.141592653589793*20*t));}
   if(weakPulse||oneWeakPulse||veryWeakPulse||highPulse||weakMismatch||weakAnti||weakNoise){
      red=uint32_t(70000+(veryWeakPulse?20:highPulse?15000:100)*wave);
      ir=uint32_t(90000+(oneWeakPulse?1000:veryWeakPulse?20:140)*wave);
      if(weakMismatch)ir=uint32_t(90000+140*std::sin(t*2*3.141592653589793*2.1));
      if(weakAnti)ir=uint32_t(90000-140*wave);
      if(weakNoise){red=uint32_t(70000+100*std::sin(t*2*3.141592653589793*13.2));ir=uint32_t(90000+140*std::sin(t*2*3.141592653589793*17.1));}
   }
   if(irOnly||irUnstable){red=70000;ir=uint32_t(90000+2100*(irUnstable?std::sin(t*2*3.141592653589793*(index<350?1.25:2.1)):wave));}
   if(saturated)red=250000;
   if(breakContact&&index>=300&&index<550)red=100;
   if(mismatch)red=uint32_t(70000+1000*std::sin(t*2*3.141592653589793*2.4));
   if(settlingShape){
     const double v=std::sin(t*2*3.141592653589793*fixtureBpm/60.0+fixturePhase);
     double r=70000+fixtureAmp*v,i=90000+fixtureAmp*1.6*v;
     const double early=std::min(std::max(t-2.0,0.0),4.0)*5000.;
     if(settlingShape==2)r+=early;
     if(settlingShape==3)i-=early;
     if(settlingShape==4){r+=early;i-=early;}
     if(settlingShape==5)r+=t*2500.;
     if(settlingShape==6)r+=t>=9?20000:0;
     if(settlingShape==7){r=70000+early;i=90000;}
     if(settlingShape==8)r+=t>=4?20000:0;
     if(settlingShape==9){r=70000+1200*std::sin(t*2*3.141592653589793*2.4)+early;}
     if(settlingShape==10){r+=early;if(t>=7)i=100;}
     if(settlingShape==11){r+=early;if(t>=9)r+=20000;}
     if(settlingShape==12)r+=t*450.; // slower trend must still obey final raw guard
     red=uint32_t(r);ir=uint32_t(i);
     if(noise){red=uint32_t(r+1200*std::sin(t*2*3.141592653589793*20));}
   }
   auto put=[&](uint8_t*p,uint32_t x){p[0]=uint8_t(x>>16);p[1]=uint8_t(x>>8);p[2]=uint8_t(x);};put(b,red);put(b+3,ir);return true;
  }
  assert(size==1);*b=reg[r];return true;
 }
 bool off()const{return (reg[9]&0x80)&&reg[0xc]==0&&reg[0xd]==0;}
};
struct Motion{
 uint32_t now=0;bool started=false,moving=false,subtle=false,missing=false,failStart=false,failStop=false;
 bool motionStart(){started=true;return !failStart;}
 bool motionStop(){if(failStop)return false;started=false;return true;}
 bool motionRead(int16_t&x,int16_t&y,int16_t&z,uint32_t&at){if(!started||missing)return false;x=moving?(now/20%2?700:-700):subtle?(now/20%2?20:-20):0;y=0;z=1000;at=now;return true;}
};
using Runtime=lab::PpgRuntime<Bus,Motion>;
struct Rig{Bus b;Motion m;lab::PpgRetained retained{};Runtime r{b,m,retained};void run(uint32_t begin,uint32_t end,bool safe=true){for(uint32_t n=begin;n<=end;n+=20){m.now=n;r.poll(n,safe);}}};
void nominal(){Rig x;x.r.recover(0);assert(x.b.writes==0);assert(x.r.start(0,true));assert(x.r.awakeRequired());x.run(20,13000);
 auto v=x.r.view();assert(v.phase==HealthPhase::Result&&v.heartRateValid&&v.bpm>=74&&v.bpm<=76&&v.sampleFresh&&!v.spo2Valid);
 assert(x.r.ratioMilli()>550&&x.r.ratioMilli()<700&&x.b.off()&&!x.m.started&&!x.r.awakeRequired()&&x.retained.armed==0);
 x.run(13020,74000);assert(!x.r.view().sampleFresh&&x.r.view().bpm==0);
}
void boundedReference(){
 using lab::ppg::Purpose;using lab::ppg::AdcChoice;using watchy::mite::OxygenReference;
 using lab::spo2ref::referencePercentMilli;
 assert(referencePercentMilli(405)==0&&referencePercentMilli(406)==97&&referencePercentMilli(440)==96&&referencePercentMilli(441)==0);
 assert(referencePercentMilli(0)==0&&referencePercentMilli(650)==0&&referencePercentMilli(65535)==0);
 Rig f;f.b.referenceRatio=.425;assert(f.r.start(0,true,true,AdcChoice::Auto,Purpose::Finger));
 assert(f.b.reg[0xa]==0x2b&&f.b.reg[8]==0x40&&f.b.reg[12]==0x26&&f.b.reg[13]==0x26);
 f.run(20,13000);auto v=f.r.view();
 std::fprintf(stderr,"synthetic finger hr=%u ratio=%u ref=%u failure=%u\n",unsigned(v.bpm),unsigned(v.ratioMilli),unsigned(v.spo2ReferencePct),unsigned(f.r.failure()));
 assert(v.heartRateValid&&v.ratioMilli>=406&&v.ratioMilli<=440&&v.spo2ReferencePct==referencePercentMilli(v.ratioMilli)&&v.spo2ReferencePct);
 assert(v.oxygenReference==OxygenReference::FingerComparison&&!v.spo2Valid&&v.spo2Pct==0&&f.b.off()&&!f.m.started);
 f.run(13020,74000);assert(!f.r.view().sampleFresh&&!f.r.view().spo2ReferencePct&&f.r.view().oxygenReference==OxygenReference::None);
 Rig w;w.b.referenceRatio=.425;w.b.referenceAmp=350;assert(w.r.start(0,true,false,AdcChoice::Auto,Purpose::WristBackground));
 assert(w.b.reg[0xa]==0x0b&&w.b.reg[8]==0x40&&w.b.reg[12]==0x18&&w.b.reg[13]==0x18);
 w.run(20,13000);v=w.r.view();
 std::fprintf(stderr,"synthetic wrist hr=%u ratio=%u ref=%u failure=%u\n",unsigned(v.bpm),unsigned(v.ratioMilli),unsigned(v.spo2ReferencePct),unsigned(w.r.failure()));
 assert(v.heartRateValid&&v.bpm%5==0&&v.ratioMilli>=406&&v.ratioMilli<=440&&v.spo2ReferencePct==referencePercentMilli(v.ratioMilli)&&v.spo2ReferencePct);
 assert(v.oxygenReference==OxygenReference::WristUncalibrated&&!v.spo2Valid&&v.spo2Pct==0&&w.b.off()&&!w.m.started);
 Rig weak;weak.b.referenceRatio=.425;weak.b.referenceAmp=25;
 assert(weak.r.start(0,true,false,AdcChoice::Auto,Purpose::WristBackground));weak.run(20,13000);v=weak.r.view();
 assert(v.heartRateValid&&!v.ratioMilli&&!v.spo2ReferencePct&&v.oxygenReference==OxygenReference::None&&!v.spo2Valid);
 Rig o;o.b.referenceRatio=.65;assert(o.r.start(0,true,true,AdcChoice::Auto,Purpose::Finger));o.run(20,13000);v=o.r.view();
 assert(v.heartRateValid&&v.ratioMilli>440&&!v.spo2ReferencePct&&v.oxygenReference==OxygenReference::None&&!v.spo2Valid);
 Rig legacy;legacy.b.referenceRatio=.425;assert(legacy.r.start(0,true,true));legacy.run(20,13000);v=legacy.r.view();
 assert(v.heartRateValid&&v.ratioMilli>=406&&v.ratioMilli<=440&&!v.spo2ReferencePct&&v.oxygenReference==OxygenReference::None);
 Rig fail;fail.b.referenceRatio=.425;assert(fail.r.start(0,true,true,AdcChoice::Auto,Purpose::Finger));fail.b.failStop=true;fail.run(20,13000);
 assert(fail.r.awakeRequired()&&fail.r.view().stopRequired&&!fail.r.view().spo2ReferencePct&&!fail.r.view().spo2Valid);
 fail.b.failStop=false;fail.r.cancel(13100);assert(fail.b.off());
 Rig moving;moving.b.referenceRatio=.425;moving.m.moving=true;assert(moving.r.start(0,true,false,AdcChoice::Auto,Purpose::WristBackground));moving.run(20,14000);
 assert(!moving.r.view().heartRateValid&&!moving.r.view().spo2ReferencePct&&!moving.r.view().spo2Valid&&moving.b.off());
 std::cout<<"PPG reference PASS: matched finger and uncalibrated wrist, bounds, old diagnostic excluded, expiry and fail-closed stop\n";
}
void rejection(){for(int i=0;i<4;i++){Rig x;if(i==0)x.b.contact=false;if(i==1)x.b.flat=true;if(i==2)x.m.moving=true;if(i==3)x.m.missing=true;
 assert(x.r.start(0,true));x.run(20,20020);assert(x.r.view().phase==HealthPhase::Fault&&!x.r.view().heartRateValid&&!x.r.view().spo2Valid&&x.b.off()&&!x.r.awakeRequired());}}
void failures(){for(int i=0;i<4;i++){Rig x;assert(x.r.start(0,true));if(i==0)x.b.ambient=true;if(i==1)x.b.overflow=true;if(i==2)x.b.failRead=true;
 if(i==3){x.run(20,20);} x.run(i==3?200:20,200);assert(x.r.view().phase==HealthPhase::Fault&&!x.r.view().heartRateValid&&x.b.off()&&!x.r.awakeRequired());}
 Rig x;x.b.wrongId=true;assert(!x.r.start(0,true));assert(x.b.writes==0&&!x.m.started&&!x.r.awakeRequired());
}
void startupGrace(){Rig x;assert(x.r.start(0,true));x.b.empty=true;x.run(160,160);assert(x.r.active());x.run(180,280);assert(!x.r.active()&&x.r.failure()==Failure::Timing&&x.b.off());}
void cancel(){Rig x;assert(!x.r.start(0,false)&&x.b.writes==0);assert(x.r.start(0,true));x.run(20,2000);x.r.cancel(2010);
 assert(x.r.view().phase==HealthPhase::Off&&!x.r.view().sampleFresh&&x.b.off()&&!x.m.started&&!x.r.awakeRequired());
 assert(x.r.start(3000,true));x.run(3020,3060,false);assert(x.r.failure()==Failure::LowBattery&&x.b.off()&&!x.r.awakeRequired());}
void stopFault(){Rig x;assert(x.r.start(0,true));x.b.failStop=true;x.r.cancel(20);assert(x.r.awakeRequired()&&x.r.view().stopRequired&&x.retained.armed==lab::ppg::Armed);
 assert(!x.r.start(40,true));x.b.failStop=false;x.r.cancel(60);assert(!x.r.awakeRequired()&&x.b.off()&&x.retained.armed==0);
 Rig y;assert(y.r.start(0,true));y.m.failStop=true;y.r.cancel(30);assert(y.r.awakeRequired()&&y.b.off());y.m.failStop=false;y.r.cancel(40);assert(!y.r.awakeRequired());
 Rig z;z.retained={lab::ppg::Armed,~lab::ppg::Armed};z.b.reg[9]=3;z.b.reg[12]=38;z.b.reg[13]=38;z.r.recover(5);assert(z.b.off()&&z.retained.armed==0&&!z.r.awakeRequired());}
}
void qualityRates(){
 for(int bpm:{45,60,90,120,150,180}){
  lab::ppg::WristWindow w;lab::ppg::Quality q=lab::ppg::Quality::NotRun;
  for(unsigned k=0;k<500;++k){const double phase=k/50.*2*3.141592653589793*bpm/60.;
    const double wave=std::sin(phase)+0.12*std::sin(phase*2+.3);
    assert(w.add(uint32_t(58000+500*wave),uint32_t(90000+950*wave)));
  }
  const auto e=w.estimate(q);assert(e.heartRateValid&&e.ratioValid&&!e.spo2Valid&&q==lab::ppg::Quality::Complete&&std::abs(int(e.bpm)-bpm)<=6);
 }
 // Very weak, flat, severe DC drift, anti-correlation and inconsistent rates.
 for(int kind=0;kind<5;++kind){
  lab::ppg::WristWindow w;lab::ppg::Quality q=lab::ppg::Quality::NotRun;
  for(unsigned k=0;k<500;++k){const double t=k/50.,wave=std::sin(t*2*3.141592653589793*1.25);
    const double a=kind==0?40:kind==1?0:1000;
    const double other=kind==3?-wave:kind==4?std::sin(t*2*3.141592653589793*(k<250?1.25:2.0)):wave;
    assert(w.add(uint32_t(70000+a*wave+(kind==2?2000*t:0)),uint32_t(90000+a*other)));
  }
  const auto e=w.estimate(q);assert(!e.heartRateValid&&!e.ratioValid&&!e.spo2Valid&&q!=lab::ppg::Quality::Complete);
 }
}
void wrist(){
 Rig low;low.b.weak=true;assert(low.r.start(0,true));low.run(20,13000);
 assert(low.r.view().heartRateValid&&low.r.diagnostics().gainChanged==1&&low.r.diagnostics().adcConfig==0x23&&low.b.off());
 assert(low.r.diagnostics().longest==500&&low.r.diagnostics().quality==lab::ppg::Quality::Complete&&!low.r.view().spo2Valid);
 Rig noisy;noisy.b.noise=true;assert(noisy.r.start(0,true));noisy.run(20,13000);
 assert(noisy.r.view().heartRateValid&&noisy.b.off()&&noisy.r.diagnostics().quality==lab::ppg::Quality::Complete);
 // Compare the same deterministic noisy input against the exact baseline estimator.
 watchy::health::PpgWindow legacy;
 for(unsigned k=100;k<600;++k){const double t=k/50.,wave=std::sin(t*2*3.141592653589793*1.25);
  assert(legacy.add(uint32_t(70000+650*wave+1100*std::sin(2*3.141592653589793*20*t)),
                    uint32_t(90000+800*wave+1200*std::cos(2*3.141592653589793*20*t))));}
 assert(!legacy.estimate({}, {},watchy::health::Source::Synthetic).heartRateValid);
 for(int kind=0;kind<5;++kind){Rig x;
  if(kind==0)x.b.bothWeak=true;
  if(kind==1)x.b.saturated=true;
  if(kind==2){x.b.weak=true;x.b.failGain=true;}
  if(kind==3)x.b.breakContact=true;
  if(kind==4)x.b.mismatch=true;
  assert(x.r.start(0,true));x.run(20,20000);
  assert(!x.r.view().heartRateValid&&!x.r.view().spo2Valid&&x.b.off()&&!x.m.started&&!x.r.awakeRequired());
  if(kind==0)assert(x.r.failure()==Failure::Timeout&&x.r.diagnostics().lowRed>0&&x.r.diagnostics().lowIr>0&&!x.r.diagnostics().gainChanged);
  if(kind==1)assert(x.r.diagnostics().highRed>0);
  if(kind==2)assert(x.r.failure()==Failure::Driver&&!x.r.diagnostics().gainChanged);
  if(kind==3)assert(x.r.diagnostics().windowResets>0&&x.r.failure()==Failure::Timeout);
  if(kind==4)assert(x.r.diagnostics().quality!=lab::ppg::Quality::Complete&&x.r.failure()==Failure::Signal);
 }
 Rig a;a.b.weak=true;assert(a.r.start(0,true));a.run(20,1700);assert(a.r.diagnostics().gainChanged==1);
 a.r.cancel(1740);assert(a.b.off()&&!a.m.started&&!a.r.awakeRequired());
}
void manualWrist(){
 using namespace lab::ppg;
 for(bool one:{false,true}){
   Rig old;old.b.weakPulse=!one;old.b.oneWeakPulse=one;assert(old.r.start(0,true));old.run(20,13000);
   assert(!old.r.view().heartRateValid&&old.r.failure()==Failure::Signal&&old.r.diagnostics().quality==Quality::Perfusion);
   Rig candidate;candidate.b.weakPulse=!one;candidate.b.oneWeakPulse=one;
   assert(candidate.r.start(0,true,true));candidate.run(20,13000);const auto v=candidate.r.view();
   const auto& d=candidate.r.diagnostics();
   assert(v.heartRateValid&&v.bpm>=74&&v.bpm<=76&&!v.spo2Valid&&v.ratioMilli==0&&candidate.r.ratioMilli()==0);
   assert(d.quality==Quality::HeartOnly&&d.detail.weakAttempt&&d.detail.rawRed==PiBand::Weak);
   assert(d.detail.rawIr==(one?PiBand::Normal:PiBand::Weak)&&candidate.b.off()&&!candidate.m.started&&!candidate.r.awakeRequired());
 }
 for(int i=0;i<9;++i){Rig x;
  if(i==0)x.b.veryWeakPulse=true;
  if(i==1)x.b.highPulse=true;
  if(i==2)x.b.weakMismatch=true;
  if(i==3)x.b.weakAnti=true;
  if(i==4)x.b.weakNoise=true;
  if(i==5)x.b.contact=false;
  if(i==6){x.b.weakPulse=true;x.m.moving=true;}
  if(i==7)x.b.breakContact=true;
  if(i==8)x.b.drift=true;
  assert(x.r.start(0,true,true));x.run(20,20000);
  assert(!x.r.view().heartRateValid&&!x.r.view().spo2Valid&&!x.r.ratioMilli()&&x.b.off()&&!x.m.started&&!x.r.awakeRequired());
  if(i==0)assert(x.r.diagnostics().detail.rawRed==PiBand::BelowWeak);
  if(i==1)assert(x.r.diagnostics().detail.rawRed==PiBand::High);
  if(i==2||i==3)assert(x.r.diagnostics().detail.weakAttempt);
 }
 // IR-only fallback requires initially acceptable raw contact but absent
 // RED pulse, independently strong IR autocorrelation and peak consensus,
 // extra motion quiet, and never publishes R or automatic schedule proof.
 Rig strictIr;strictIr.b.irOnly=true;assert(strictIr.r.start(0,true));strictIr.run(20,13000);
 assert(!strictIr.r.view().heartRateValid&&strictIr.r.failure()==Failure::Signal);
 Rig iris;iris.b.irOnly=true;assert(iris.r.start(0,true,true));iris.run(20,13000);
 assert(iris.r.view().heartRateValid&&iris.r.view().bpm>=74&&iris.r.view().bpm<=76&&!iris.r.ratioMilli()&&!iris.r.view().spo2Valid);
 assert(iris.r.diagnostics().quality==Quality::HeartIrOnly&&iris.r.diagnostics().detail.irAttempt&&iris.r.diagnostics().irQuiet&&iris.b.off());
 Rig micro;micro.b.irOnly=true;micro.m.subtle=true;assert(micro.r.start(0,true,true));micro.run(20,13000);
 assert(!micro.r.view().heartRateValid&&!micro.r.diagnostics().irQuiet&&micro.r.diagnostics().longest==500&&micro.b.off());
 Rig unstable;unstable.b.irUnstable=true;assert(unstable.r.start(0,true,true));unstable.run(20,13000);
 assert(!unstable.r.view().heartRateValid&&unstable.r.diagnostics().detail.irAttempt&&unstable.b.off());
 // Manual-only, explicitly chosen ADC profile changes no LED, cadence or
 // stop behavior. A background request for a fixed profile is rejected.
 Rig a;
 assert(!a.r.start(0,true,false,AdcChoice::Fixed4)&&!a.b.writes);
 assert(!a.r.start(0,true,true,static_cast<AdcChoice>(99))&&!a.b.writes);
 assert(a.r.start(0,true,true,AdcChoice::Fixed4));assert(a.b.reg[0x0a]==0x23&&a.b.reg[12]==38&&a.b.reg[13]==38);
 a.run(20,13000);assert(a.r.view().heartRateValid&&a.r.diagnostics().adcChoice==AdcChoice::Fixed4&&a.b.off()&&!a.r.diagnostics().gainChanged);
 assert(a.r.start(14000,true,true,AdcChoice::Fixed8));assert(a.b.reg[0x0a]==0x43&&a.b.reg[12]==38&&a.b.reg[13]==38);
 a.r.cancel(14020);assert(a.b.off()&&!a.m.started);
 Rig failure;failure.b.failGain=true;assert(!failure.r.start(0,true,true,AdcChoice::Fixed4));
 assert(failure.b.off()&&!failure.m.started&&!failure.r.awakeRequired());
}
#ifdef PPG_SETTLING_COMPARE
struct Outcome{bool hr=false,ratio=false;uint16_t bpm=0;unsigned restarts=0,checks=0,rejects=0;};
template<class R> Outcome drive(Bus& b,Motion& m,R& r,bool manual=true){
 assert(r.start(0,true,manual));
 for(unsigned n=20;n<=20000&&r.active();n+=20){m.now=n;r.poll(n,true);}
 assert(!r.active()&&b.off()&&!m.started&&!r.awakeRequired()&&!r.view().spo2Valid);
 return {r.view().heartRateValid,bool(r.ratioMilli()),r.view().bpm,0,0,0};
}
Outcome before(int shape,double bpm=75,double amp=1000,double phase=0,bool manual=true){
 Bus b;Motion m;baseline_lab::PpgRetained retained{};baseline_lab::PpgRuntime<Bus,Motion> r(b,m,retained);
 b.settlingShape=shape;b.fixtureBpm=bpm;b.fixtureAmp=amp;b.fixturePhase=phase;
 return drive(b,m,r,manual);
}
Outcome after(int shape,double bpm=75,double amp=1000,double phase=0,bool manual=true){
 Rig x;x.b.settlingShape=shape;x.b.fixtureBpm=bpm;x.b.fixtureAmp=amp;x.b.fixturePhase=phase;
 auto out=drive(x.b,x.m,x.r,manual);const auto& d=x.r.diagnostics();
 out.restarts=d.settleRestarts;out.checks=d.settleChecks;out.rejects=d.settleRejects;
 assert(out.restarts<=1);
 if(!manual)assert(!out.restarts&&!out.checks&&!out.rejects);
 if(out.hr)assert(d.longest==500&&d.detail.stage==lab::ppg::QualityStage::Complete);
 return out;
}
void settlingCompare(){
 using namespace lab::ppg;
 unsigned stableAccepted=0,stableRejected=0,improved=0,negative=0;
 for(double bpm:{35.,40.,45.,60.,75.,90.,120.,150.,180.,196.})
 for(double amp:{100.,300.,1000.,6000.,8500.})for(double phase:{0.,.6,1.8,3.,4.7,5.9}){
  auto a=before(1,bpm,amp,phase),b=after(1,bpm,amp,phase);
  if(a.hr){++stableAccepted;if(!b.hr||a.ratio!=b.ratio||a.bpm!=b.bpm)std::printf("stable mismatch bpm %.0f amp %.0f phase %.1f %d/%d %u/%u %u\n",bpm,amp,phase,a.hr,b.hr,a.bpm,b.bpm,b.restarts);assert(b.hr&&a.ratio==b.ratio&&a.bpm==b.bpm);}
  else{++stableRejected;assert(!b.hr);}
  // Background is intentionally unchanged, including on these edge rates.
  auto x=before(1,bpm,amp,phase,false),y=after(1,bpm,amp,phase,false);
  assert(x.hr==y.hr&&x.ratio==y.ratio&&x.bpm==y.bpm);
 }
 for(int k:{2,3,4,8}){
  auto a=before(k),b=after(k);
  if(!a.hr&&b.hr&&b.ratio&&b.restarts==1)++improved;
  assert(!a.hr&&b.hr&&b.ratio&&b.restarts==1&&b.bpm>=74&&b.bpm<=76);
 }
 for(int k:{5,6,7,9,10,11}){
  auto a=before(k),b=after(k);if(a.hr||b.hr||b.ratio)std::fprintf(stderr,"negative mismatch shape %d baseline %d candidate %d restarts %u\n",k,a.hr,b.hr,b.restarts);assert(!a.hr&&!b.hr&&!b.ratio);++negative;
 }
 // Direct bounds: identical constant blocks, exactly 3%, just over 3%,
 // and opposite slope signs. These are preflight only, not pulse evidence.
 for(int delta:{0,2100,2101}){
   WristWindow w;
   for(unsigned k=0;k<200;++k)assert(w.add(70000+(k>=100?delta:0),90000));
   auto d=w.provisionalTrend();assert(d.rejectMask==(delta>2100?1:0)&&d.redThresholdPermille==30&&d.irThresholdPermille==30);
 }
 WristWindow p;for(unsigned k=0;k<200;++k)assert(p.add(k<100?70000:75000,k<100?90000:83000));
 auto pD=p.provisionalTrend();assert(pD.rejectMask==3&&pD.red==TrendBand::UpOver6&&pD.ir==TrendBand::DownOver6);
 // Full raw drift with normal pulsation, distinguish both channels and
 // unassessed filtered/half stages. Later drift after 200 is not rescued.
 WristWindow q;for(unsigned k=0;k<500;++k){
  const auto w=std::sin(k/50.*2*3.141592653589793*1.25);
  assert(q.add(uint32_t(70000+1000*w+k*28),uint32_t(90000+1600*w-k*30)));
 }
 Quality state;QualityDetail detail;assert(!q.estimate(state,detail,true).heartRateValid);
 assert(state==Quality::Drift&&detail.stage==QualityStage::RawDrift&&detail.fullDriftMask==3);
 assert(detail.redTrend.full==TrendBand::UpOver6&&detail.irTrend.full==TrendBand::DownOver6);
 assert(detail.filteredRed==PiBand::Unknown&&detail.half1Red==PiBand::Unknown&&detail.halfDriftMask==0);
 // Full baseline can be flat while one or both half-window fits fail.
 WristWindow h;for(unsigned k=0;k<500;++k){
  const double wave=std::sin(k/50.*2*3.141592653589793*1.25);
  const double triangle=50.*std::min(k,499u-k);
  assert(h.add(uint32_t(70000+1000*wave+triangle),uint32_t(90000+1600*wave)));
 }
 Quality hq;QualityDetail hd;assert(!h.estimate(hq,hd,true).heartRateValid);
 assert(hq==Quality::Drift&&hd.stage==QualityStage::HalfDrift&&hd.fullDriftMask==0&&(hd.halfDriftMask&5)==5);
 assert(hd.filteredRed!=PiBand::Unknown&&hd.half1Red!=PiBand::Unknown);
 Rig shortTime;assert(shortTime.r.start(0,true,true));
 for(unsigned n=10;n<=8000&&shortTime.r.active();n+=10){shortTime.m.now=n;shortTime.r.poll(n,true);}
 assert(shortTime.r.failure()==Failure::Timing&&shortTime.r.diagnostics().timing==TimingDetail::ProvisionalShort&&shortTime.b.off());
 Rig longTime;assert(longTime.r.start(0,true,true));
 for(unsigned n=24;n<=9000&&longTime.r.active();n+=24){longTime.m.now=n;longTime.r.poll(n,true);}
 assert(longTime.r.failure()==Failure::Timing&&longTime.r.diagnostics().timing==TimingDetail::ProvisionalLong&&longTime.b.off());
 Rig t;t.b.settlingShape=4;assert(t.r.start(0,true,true));t.run(20,6500);
 assert(t.r.active()&&t.r.diagnostics().settleRestarts==1&&t.r.diagnostics().lastSettleRejected.rejectMask==3);
 t.m.moving=true;t.run(6520,7300);t.m.moving=false;t.run(7320,15000);
 assert(t.r.diagnostics().settleRestarts==1);t.r.cancel(15020);assert(t.b.off()&&!t.r.awakeRequired());
 Rig cancel;cancel.b.settlingShape=2;assert(cancel.r.start(0,true,true));cancel.r.cancel(20);assert(cancel.b.off()&&!cancel.r.awakeRequired());
 std::printf("PASS settling comparison: %u stable accepted equivalently, %u stable rejected equivalently, %u early transient recoveries, %u persistent/late/invalid negatives rejected; identical background; boundary/dual drift/stop guards\n",stableAccepted,stableRejected,improved,negative);
}
#endif
#ifdef WATCHY_PPG_CAPTURE
void offlineCapture(){
 using namespace lab::ppgcap;
 Capture cap;Row row{};Meta meta{};
 assert(!cap.armOffline(Label::Wrist,0,false,true));
 assert(!cap.armOffline(Label::Wrist,0,true,false));
 assert(!cap.armOffline(Label::None,0,true,true));
 assert(cap.armOffline(Label::Wrist,100,true,true)&&cap.state()==State::OfflineArmed&&cap.sleepBlocked());
 cap.begin(120,true);assert(cap.state()==State::Off&&!cap.sleepBlocked()); // physical start before observed unplug
 assert(cap.armOffline(Label::Wrist,100,true,true));cap.service(150,false);assert(cap.state()==State::OfflineDetached&&cap.sleepBlocked());
 cap.service(200,true);assert(cap.state()==State::Off&&!cap.sleepBlocked()); // early replug before start
 assert(cap.armOffline(Label::Wrist,100,true,true));cap.service(60099,false);assert(cap.state()==State::OfflineDetached);
 cap.service(60100,false);assert(cap.state()==State::Off&&!cap.sleepBlocked()); // no deadline extension
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,false);
 assert(cap.state()==State::Off&&!cap.sleepBlocked()); // no background
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);
 assert(cap.state()==State::Recording&&cap.sleepBlocked());assert(cap.add(100,200,3,0,1,0x43,0)==0);
 cap.service(4,true);assert(cap.state()==State::Off&&!cap.sleepBlocked()&&cap.meta().count==0); // early replug during run
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);
 cap.finish(100,true,meta);assert(cap.state()==State::OfflineFinished&&cap.sleepBlocked());
 assert(!cap.beginExport(101,true,true)&&cap.state()==State::Off); // reconnect before observed detached terminal
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);
 assert(cap.add(100,200,3,0,1,0x43,0)==0);
 cap.finish(100,true,meta);cap.service(101,false);assert(cap.state()==State::Ready&&cap.sleepBlocked());
 assert(!cap.beginExport(102,false,true)&&cap.state()==State::Ready);
 assert(!cap.row(0,row,103,true,true)); // explicit export still required
 assert(cap.beginExport(104,true,true)&&cap.row(0,row,105,true,true)&&row.red==100);
 cap.service(106,false);assert(cap.state()==State::Off&&cap.meta().count==0&&!cap.sleepBlocked()); // detach after rejoin
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);cap.finish(100,true,meta);
 cap.service(101,false);cap.service(100+Capture::ExportMs-1,true);assert(cap.state()==State::Ready);
 assert(!cap.beginExport(100+Capture::ExportMs,true,true)&&cap.state()==State::Off&&!cap.sleepBlocked());
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);
 cap.service(2+Capture::RecordingLeaseMs,false);assert(cap.state()==State::Off&&!cap.sleepBlocked()); // independent finite RAM lease
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);
 cap.finish(3,false,meta);assert(cap.state()==State::Off&&!cap.sleepBlocked());
 assert(cap.armOffline(Label::Wrist,UINT32_MAX-100,true,true));
 cap.service(100,false);cap.begin(101,true);cap.finish(200,true,meta);cap.service(201,false);
 assert(cap.state()==State::Ready&&cap.beginExport(202,true,true));cap.clear();assert(!cap.sleepBlocked());
 // Actual owner values only: no recording of invalid or cached timestamps.
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);
 cap.addMotion(10,false,false,0,0,0,0);cap.addMotion(11,true,false,99,0,0,0);
 cap.addMotion(22,true,true,22,-20,30,990);cap.addMotion(23,true,true,22,-20,30,990);
 cap.addMotion(24,true,true,21,0,0,1000);cap.addMotion(102,true,true,102,35,-70,1005);
 assert(cap.motionMeta().count==2&&cap.motionMeta().missing==1&&cap.motionMeta().invalidTime==1&&cap.motionMeta().duplicate==1&&cap.motionMeta().nonmonotonic==1&&cap.motionMeta().gaps==1&&cap.motionMeta().maxGapMs==80);
 cap.finish(110,true,meta);cap.service(111,false);
 MotionRow motionRow{};assert(!cap.beginMotionExport(112,true,true));assert(cap.beginExport(113,true,true));
 assert(!cap.motionRow(0,motionRow,113,true,true)&&cap.beginMotionExport(114,true,true));
 assert(cap.motionRow(0,motionRow,114,true,true)&&motionRow.x==-20&&motionRow.y==30&&motionRow.z==990&&motionRow.sampleMs==20&&motionRow.pollMs==20);
 cap.clear();assert(cap.motionMeta().count==0&&!cap.motionRow(0,motionRow,115,true,true));
 assert(cap.armOffline(Label::Wrist,0,true,true));cap.service(1,false);cap.begin(2,true);
 for(unsigned i=0;i<=Capture::MotionCapacity;++i)cap.addMotion(2+i,true,true,2+i,0,0,1000);
 assert(cap.motionMeta().count==Capture::MotionCapacity&&cap.motionMeta().truncated);cap.clear();
 assert(cap.arm(Label::Wrist,0,true,true));cap.begin(0,true);cap.addMotion(1,true,true,1,0,0,1000);
 assert(cap.motionMeta().count==0);cap.clear(); // ordinary USB capture unchanged
 // Real PpgRuntime test entry: capture lease alone never activates an owner.
 auto runOffline=[](Rig& x,uint32_t begin,uint32_t end){
  for(uint32_t n=begin;n<=end;n+=20){
   x.m.now=n;x.r.captureService(n,false);x.r.poll(n,true);
   if(x.r.capture().offline())x.r.captureService(n,false);
  }
 };
 Rig good;assert(good.r.capture().armOffline(Label::Wrist,0,true,true));
 good.r.captureService(20,false);assert(good.b.writes==0&&!good.m.started&&!good.r.awakeRequired()&&good.r.capture().sleepBlocked());
 assert(good.r.start(40,true,true));runOffline(good,60,13040);
 auto& g=good.r.capture();assert(g.state()==State::Ready&&g.meta().accepted==500&&g.meta().bpm&&g.meta().shutdownVerified);
 assert(good.b.off()&&!good.r.awakeRequired()&&g.sleepBlocked());
 assert(g.beginExport(13100,true,true)&&g.row(0,row,13100,true,true)&&(row.flags&Warming));
 g.clear();assert(!g.sleepBlocked());
 Rig early;assert(early.r.capture().armOffline(Label::Wrist,0,true,true));early.r.captureService(20,false);
 assert(early.r.start(40,true,true));runOffline(early,60,4000);
 early.r.captureService(4020,true);assert(early.r.active()&&early.r.capture().state()==State::Off);
 early.run(4020,13040);assert(early.b.off()&&!early.r.awakeRequired()&&!early.r.capture().beginExport(13100,true,true));
 Rig neg;neg.b.contact=false;assert(neg.r.capture().armOffline(Label::NoContact,0,true,true));neg.r.captureService(20,false);
 assert(neg.r.start(40,true,true));runOffline(neg,60,20040);
 assert(neg.b.off()&&!neg.r.awakeRequired()&&neg.r.capture().state()==State::Ready&&neg.r.capture().meta().failure==uint8_t(Failure::Timeout)&&neg.r.capture().meta().count>900);
 assert(neg.r.capture().beginExport(20100,true,true));
 Rig cancel;assert(cancel.r.capture().armOffline(Label::Cancel,0,true,true));cancel.r.captureService(20,false);
 assert(cancel.r.start(40,true,true));runOffline(cancel,60,2500);cancel.r.cancel(2520);cancel.r.captureService(2520,false);
 assert(cancel.b.off()&&!cancel.r.awakeRequired()&&cancel.r.capture().state()==State::Ready&&cancel.r.capture().meta().failure==uint8_t(Failure::Cancelled));
 Rig bad;assert(bad.r.capture().armOffline(Label::Wrist,0,true,true));bad.r.captureService(20,false);
 assert(bad.r.start(40,true,true));runOffline(bad,60,2500);bad.b.failStop=true;bad.r.cancel(2520);
 assert(bad.r.awakeRequired()&&bad.r.capture().state()==State::Off&&!bad.r.capture().sleepBlocked());
 bad.b.failStop=false;bad.r.cancel(2540);assert(bad.b.off()&&!bad.r.awakeRequired()&&!bad.r.capture().beginExport(2600,true,true));
 std::cout<<"PPG offline PASS: physical-start/detach order, no background, early reconnect, verified detached terminal, explicit one rejoin/export, clear/reset lease, arm/record/terminal expiry/wrap, actual valid/timeout/cancel/fault owner path\n";
}
void diagnosticCapture(){
 using namespace lab::ppgcap;
 Rig ordinary;assert(ordinary.r.start(0,true,true));ordinary.run(20,13000);
 assert(ordinary.r.capture().state()==State::Off);
 Rig x;auto& cap=x.r.capture();
 assert(!cap.arm(Label::Wrist,0,false,true)&&!cap.arm(Label::Wrist,0,true,false));
 assert(cap.arm(Label::Wrist,0,true,true)&&x.r.start(0,true,true));
 x.run(20,2500);assert(cap.state()==State::Recording&&cap.meta().count>100);
 Row r{};assert(!cap.row(0,r,2500,true,false)&&!cap.beginExport(2500,true,false));
 x.run(2520,13000);assert(cap.state()==State::Ready&&x.b.off()&&cap.meta().shutdownVerified);
 assert(cap.meta().bpm&&cap.meta().ratio&&cap.meta().accepted==500&&cap.meta().longest==500);
 assert(!cap.row(0,r,13000,true,true)&&cap.beginExport(13000,true,true)&&cap.row(0,r,13000,true,true));
 assert(r.flags&Warming&&r.flags&BatchComplete&&r.position==0);
 unsigned admitted=0;for(unsigned i=0;i<cap.meta().count;++i){
   assert(cap.row(uint16_t(i),r,13000,true,true));
   if(r.flags&Admitted)++admitted;
 }
 assert(admitted==500);
 cap.service(13020,false);assert(cap.state()==State::Off&&cap.meta().count==0&&!cap.row(0,r,13020,true,true));
 Rig negative;negative.b.contact=false;assert(negative.r.capture().arm(Label::NoContact,0,true,true)&&negative.r.start(0,true,true));
 negative.run(20,20000);auto& n=negative.r.capture();assert(n.state()==State::Ready&&n.meta().failure==uint8_t(Failure::Timeout)&&n.meta().count>900&&n.meta().accepted==0);
 assert(n.beginExport(20000,true,true)&&n.row(500,r,20000,true,true)&&!(r.flags&Contact)&&!(r.flags&Admitted));
 n.clear();assert(n.state()==State::Off&&n.meta().count==0);
 Rig stop;assert(stop.r.capture().arm(Label::Cancel,0,true,true)&&stop.r.start(0,true,true));stop.run(20,2400);
 stop.b.failStop=true;stop.r.cancel(2420);assert(stop.r.capture().state()==State::Off&&stop.r.awakeRequired());
 stop.b.failStop=false;stop.r.cancel(2440);assert(stop.b.off()&&!stop.r.capture().beginExport(2440,true,true));
 Rig bg;assert(bg.r.capture().arm(Label::Wrist,0,true,true)&&bg.r.start(0,true,false));assert(bg.r.capture().state()==State::Off);bg.r.cancel(20);
 Rig expire;assert(expire.r.capture().arm(Label::Wrist,0,true,true));
 expire.r.captureService(60000,true);assert(expire.r.capture().state()==State::Off);
 Rig detach;assert(detach.r.capture().arm(Label::Wrist,0,true,true)&&detach.r.start(0,true,true));
 detach.run(20,2100);detach.r.captureService(2120,false);detach.run(2140,13000);
 assert(detach.b.off()&&detach.r.capture().state()==State::Off);
 Capture bounded;assert(bounded.arm(Label::Wrist,0,true,true));bounded.begin(0,true);
 for(unsigned i=0;i<Capture::Capacity;++i)assert(bounded.add(100,200,100,0,1,0x43,0)==i);
 assert(bounded.add(100,200,100,0,1,0x43,0)==UINT16_MAX&&bounded.meta().truncated);
 bounded.finish(100,true,Meta{});assert(bounded.beginExport(100,true,true));
 bounded.service(100+Capture::ExportMs,true);assert(bounded.state()==State::Off&&bounded.meta().count==0);
 std::cout<<"PPG capture PASS: opt-in, warm/no-contact raw rows, terminal export, no active output, clear/detach/expiration, cancellation and failed shutdown, background exclusion, bounded overflow\n";
}
#endif
int main(){
#ifdef WATCHY_PPG_CAPTURE
 diagnosticCapture();offlineCapture();
#endif
#ifdef PPG_SETTLING_COMPARE
 settlingCompare();
#endif
 boundedReference();manualWrist();qualityRates();wrist();nominal();rejection();failures();startupGrace();cancel();stopFault();std::cout<<"PPG runtime: 10 groups PASS (manual weak HR only and ADC profile) (wrist gain/filter and safety); physical provenance path mocked, 75 bpm synthetic pulse, SpO2 invalid absent calibration\n";}
