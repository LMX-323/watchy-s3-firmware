#pragma once
#include "health.hpp"
#include "ppg_quality.hpp"
#include "ui/mite_inspired/mite_ui.hpp"
#include <cstdint>
#include <algorithm>
namespace lab {
struct PpgRetained{uint32_t armed,complement;};
namespace ppg {
constexpr uint32_t Armed=0x50475031u;
constexpr uint8_t Address=0x57,Part=0x15,Mode=0x09,LedRed=0x0c,LedIr=0x0d;
enum class Failure:uint8_t{None,Unavailable,LowBattery,Motion,Driver,Contact,Signal,Timing,Timeout,Cancelled,StopUnverified};
enum class AdcChoice:uint8_t{Auto,Fixed8,Fixed4};
struct Diagnostics{
 uint16_t motionMissing=0,motionGate=0,lowRed=0,lowIr=0,highRed=0,highIr=0,accepted=0,windowResets=0,longest=0;
 uint8_t gainChanged=0,adcConfig=0x43;Quality quality=Quality::NotRun;
 QualityDetail detail{};bool irQuiet=false;AdcChoice adcChoice=AdcChoice::Auto;
};
}
// Driver owns only MAX30102. Step owner handles BMA422 motion on same serial bus.
// No samples leave RAM; no networking, TF/NVS, or medical claims.
template<class Bus,class Motion>
class PpgRuntime{
  Bus& bus_;Motion& motion_;PpgRetained& retained_;
  ppg::WristWindow window_{};
  ppg::Diagnostics diag_{};
  uint8_t weakStreak_=0;bool gainDone_=false,manual_=false;
  watchy::health::MotionGate motionGate_{};
  watchy::mite::HealthView v_{};
  watchy::health::Estimate pending_{};
  ppg::Failure failure_=ppg::Failure::None;
  bool active_=false,maxTouched_=false,motionTouched_=false,unsafe_=false;
  uint32_t start_=0,lastPoll_=0,lastData_=0,lastMotion_=0,result_=0,windowAt_=0;
  bool seenMotion_=false,firstPoll_=true,irMotionQuiet_=true;
  int16_t motionX_=0,motionY_=0,motionZ_=0,anchorX_=0,anchorY_=0,anchorZ_=0;
  uint16_t ratio_=0;
  static constexpr uint32_t LimitMs=20000,FreshMs=60000;
  static constexpr uint32_t MinSample=12000,MaxSample=240000;
  static constexpr uint8_t AdcDefault=0x43,AdcHighGain=0x23,LedCurrent=0x26;
  static void inc(uint16_t& x){if(x!=UINT16_MAX)++x;}
  bool read(uint8_t r,uint8_t*b,size_t n){return bus_.read(ppg::Address,r,b,n);}
  bool wr(uint8_t r,uint8_t v){return bus_.write(ppg::Address,r,v);}
  bool check(uint8_t r,uint8_t expected,uint8_t mask=255){uint8_t v=0;return read(r,&v,1)&&(v&mask)==expected;}
  bool identify(){return bus_.begin()&&check(0xff,ppg::Part);}
  bool maxStop(){
    if(!maxTouched_)return true;
    // Attempt each operation even if an earlier transfer failed.
    const bool a=wr(ppg::Mode,0x83),b=wr(ppg::LedRed,0),c=wr(ppg::LedIr,0);
    const bool d=check(ppg::Mode,0x80,0x80),e=check(ppg::LedRed,0),f=check(ppg::LedIr,0);
    if(a&&b&&c&&d&&e&&f){maxTouched_=false;retained_={};return true;}return false;
  }
  bool maxStart(){
    if(!identify())return false;
    // Mark before any write, including LED config, to recover across unexpected MCU reset.
    retained_.complement=~ppg::Armed;retained_.armed=ppg::Armed;maxTouched_=true;
    if(!maxStop())return false;
    retained_.complement=~ppg::Armed;retained_.armed=ppg::Armed;maxTouched_=true;
    uint8_t status[2]{};
    return wr(2,0)&&wr(3,0)&&wr(4,0)&&wr(5,0)&&wr(6,0)&&wr(8,0)&&
      wr(0x0a,diag_.adcConfig)&&wr(ppg::LedRed,LedCurrent)&&wr(ppg::LedIr,LedCurrent)&&read(0,status,2)&&
      wr(ppg::Mode,3)&&check(ppg::Mode,3)&&check(0x0a,diag_.adcConfig)&&check(ppg::LedRed,LedCurrent)&&check(ppg::LedIr,LedCurrent);
  }
  bool changeGain(){
    // One bounded range change during warmup: same current, pulse width/rate.
    // Keep retained arm and fail-closed stop path across all writes.
    uint8_t status[2]{};
    return wr(ppg::Mode,0x83)&&check(ppg::Mode,0x80,0x80)&&
      wr(4,0)&&wr(5,0)&&wr(6,0)&&check(4,0)&&check(5,0)&&check(6,0)&&wr(0x0a,AdcHighGain)&&check(0x0a,AdcHighGain)&&
      read(0,status,2)&&!(status[0]&0x21u)&&wr(ppg::Mode,3)&&check(ppg::Mode,3)&&
      check(ppg::LedRed,LedCurrent)&&check(ppg::LedIr,LedCurrent);
  }
  void clearWindow(){if(window_.count()){inc(diag_.windowResets);window_.clear();}windowAt_=0;v_.progressPct=0;irMotionQuiet_=true;}
  void clearResult(){v_.sampleFresh=v_.heartRateValid=v_.spo2Valid=false;v_.bpm=v_.spo2Pct=0;ratio_=0;v_.ratioMilli=0;}
  void finish(ppg::Failure reason,uint32_t now){
    active_=false;window_.clear();windowAt_=0;v_.progressPct=0;motionGate_.reset();
    const bool optical=maxStop();
    const bool movement=!motionTouched_||motion_.motionStop();
    if(movement)motionTouched_=false;
    const bool done=optical&&movement;
    unsafe_=!done;v_.stopRequired=unsafe_;
    failure_=done?reason:ppg::Failure::StopUnverified;
    clearResult();
    if(done&&reason==ppg::Failure::None&&pending_.heartRateValid){
      v_.phase=watchy::mite::HealthPhase::Result;v_.signal=watchy::mite::Signal::Good;
      v_.sampleFresh=true;v_.heartRateValid=true;v_.bpm=pending_.bpm;
      // No physical calibration provenance exists for the final board/optical cover.
      // The v011 core can apply a verified physical Calibration when one is available;
      // leave percentage invalid instead of substituting another sensor's coefficients.
      ratio_=pending_.ratioValid?pending_.ratioMilli:0;v_.ratioMilli=ratio_;
      result_=now;
    }else{
      v_.phase=reason==ppg::Failure::Cancelled&&done?watchy::mite::HealthPhase::Off:watchy::mite::HealthPhase::Fault;
      v_.signal=watchy::mite::Signal::Poor;
    }
    pending_={};v_.manualStartAllowed=false;
  }
  static uint32_t unpack(const uint8_t*p){return ((uint32_t(p[0])<<16)|(uint32_t(p[1])<<8)|p[2])&0x3ffffu;}
public:
  PpgRuntime(Bus& bus,Motion& motion,PpgRetained& retained):bus_(bus),motion_(motion),retained_(retained){}
  const watchy::mite::HealthView& view()const{return v_;}
  ppg::Failure failure()const{return failure_;}
  const ppg::Diagnostics& diagnostics()const{return diag_;}
  uint16_t ratioMilli()const{return ratio_;}
  bool awakeRequired()const{return active_||unsafe_;}
  bool active()const{return active_;}
  void discardResult(){if(!awakeRequired()){clearResult();v_.phase=watchy::mite::HealthPhase::Off;v_.signal=watchy::mite::Signal::Unknown;}}
  // No boot scan; recover only if our previous MCU instance exposed this sensor.
  void recover(uint32_t now){
    if(retained_.armed!=ppg::Armed||retained_.complement!=~ppg::Armed)return;
    if(!identify()){unsafe_=true;v_.stopRequired=true;failure_=ppg::Failure::StopUnverified;v_.phase=watchy::mite::HealthPhase::Fault;return;}
    maxTouched_=true;finish(ppg::Failure::Cancelled,now);
  }
  void availability(bool canStart){v_.manualStartAllowed=canStart&&!awakeRequired();}
  bool start(uint32_t now,bool allowed,bool manual=false,ppg::AdcChoice adc=ppg::AdcChoice::Auto){
    if(awakeRequired()||!allowed||(!manual&&adc!=ppg::AdcChoice::Auto)||
       (adc!=ppg::AdcChoice::Auto&&adc!=ppg::AdcChoice::Fixed8&&adc!=ppg::AdcChoice::Fixed4))return false;
    clearResult();clearWindow();diag_={};diag_.adcChoice=adc;
    diag_.adcConfig=adc==ppg::AdcChoice::Fixed4?AdcHighGain:AdcDefault;
    weakStreak_=0;gainDone_=adc!=ppg::AdcChoice::Auto;manual_=manual;motionGate_.reset();seenMotion_=false;firstPoll_=true;
    motionTouched_=true; // motionStart may partially expose hardware
    if(!motion_.motionStart()){finish(ppg::Failure::Unavailable,now);return false;}
    if(!maxStart()){finish(ppg::Failure::Driver,now);return false;}
    start_=lastPoll_=lastData_=now;active_=true;unsafe_=false;
    v_.phase=watchy::mite::HealthPhase::Warming;v_.signal=watchy::mite::Signal::Unknown;v_.manualStartAllowed=false;
    failure_=ppg::Failure::None;return true;
  }
  void cancel(uint32_t now){
    if(!awakeRequired())return;
    if(unsafe_&&!maxTouched_&&retained_.armed==ppg::Armed){
      if(!identify())return;
      maxTouched_=true;
    }
    finish(ppg::Failure::Cancelled,now);
  }
  void poll(uint32_t now,bool safe){
    if(!active_){
      if(v_.sampleFresh&&uint32_t(now-result_)>=FreshMs){
        clearResult();v_.phase=watchy::mite::HealthPhase::Off;v_.signal=watchy::mite::Signal::Unknown;
      }
      return;
    }
    if(!safe){finish(ppg::Failure::LowBattery,now);return;}
    if(uint32_t(now-start_)>=LimitMs){finish(ppg::Failure::Timeout,now);return;}
    if(uint32_t(now-lastPoll_)<20)return;
    if(!firstPoll_&&uint32_t(now-lastPoll_)>120){finish(ppg::Failure::Timing,now);return;}
    if(firstPoll_)lastData_=now; // sensor setup is not missing-data time; session limit still starts at start_
    lastPoll_=now;firstPoll_=false;
    int16_t x=0,y=0,z=0;uint32_t at=0;
    const bool mv=motion_.motionRead(x,y,z,at)&&(uint32_t(now-at)<=60||uint32_t(at-now)<=10)&&uint32_t(at-start_)<=uint32_t(now-start_)+10;
    if(mv&&(!seenMotion_||lastMotion_!=at)){
      watchy::health::AccelSample a{uint64_t(uint32_t(at-start_)),x,y,z};
      if(window_.count()){
        const int change=std::abs(int(x)-motionX_)+std::abs(int(y)-motionY_)+std::abs(int(z)-motionZ_);
        const int total=std::abs(int(x)-anchorX_)+std::abs(int(y)-anchorY_)+std::abs(int(z)-anchorZ_);
        if(change>25||total>75)irMotionQuiet_=false;
      }
      motionX_=x;motionY_=y;motionZ_=z;
      if(!motionGate_.update(a))clearWindow();
      seenMotion_=true;lastMotion_=at;
    }else if(!mv){inc(diag_.motionMissing);motionGate_.reset();clearWindow();}
    const bool steady=mv&&motionGate_.stableAt(uint32_t(now-start_));
    if(!steady){inc(diag_.motionGate);weakStreak_=0;clearWindow();v_.signal=watchy::mite::Signal::Poor;}
    uint8_t status[2]{},ptr[3]{};
    if(!read(0,status,2)||!read(4,ptr,3)){finish(ppg::Failure::Driver,now);return;}
    const uint8_t n=uint8_t((unsigned(ptr[0])+32u-unsigned(ptr[2]))&31u);
    if((status[0]&0x21u)||ptr[1]!=0||ptr[0]>31||ptr[2]>31||(!n&&(status[0]&0x80u))||n>6){
      finish(ppg::Failure::Timing,now);return;
    }
    if(!n){if(uint32_t(now-lastData_)>100)finish(ppg::Failure::Timing,now);return;}
    lastData_=now;
    // At most 4 red/IR pairs per bounded transaction; keep residual FIFO data
    // for next poll, but any growing backlog is rejected above.
    const uint8_t take=std::min<uint8_t>(n,4);uint8_t bytes[24]{};
    if(!read(7,bytes,size_t(take)*6)){finish(ppg::Failure::Driver,now);return;}
    if(!steady)return;
    if(uint32_t(now-start_)<2000){
      // Require at least 40 consecutive quiet samples with one channel already
      // in contact range and the other weak but above half the original floor.
      // Both channels must have headroom when ADC sensitivity doubles.
      if(!gainDone_&&uint32_t(now-start_)<1600){
        for(uint8_t j=0;j<take;++j){
          const auto r=unpack(bytes+6*j),i=unpack(bytes+6*j+3);
          const bool weak=(r>=6000&&i>=6000&&r<=100000&&i<=100000&&
            ((r<12000&&i>=12000)||(i<12000&&r>=12000)));
          weakStreak_=weak?uint8_t(weakStreak_+1):0;
          if(weakStreak_>=40){
            gainDone_=true;
            if(!changeGain()){finish(ppg::Failure::Driver,now);return;}
            diag_.gainChanged=1;diag_.adcConfig=AdcHighGain;lastData_=now;
            return; // flush all pre-change samples; normal 2s warmup remains.
          }
        }
      }
      return;
    }
    v_.phase=watchy::mite::HealthPhase::Measuring;
    for(uint8_t j=0;j<take;j++){
      const auto red=unpack(bytes+6*j),ir=unpack(bytes+6*j+3);
      if(red<MinSample||ir<MinSample||red>MaxSample||ir>MaxSample){
        if(red<MinSample)inc(diag_.lowRed);
        if(ir<MinSample)inc(diag_.lowIr);
        if(red>MaxSample)inc(diag_.highRed);
        if(ir>MaxSample)inc(diag_.highIr);
        clearWindow();v_.signal=watchy::mite::Signal::Poor;continue;
      }
      if(!window_.count()){windowAt_=now;irMotionQuiet_=true;anchorX_=motionX_;anchorY_=motionY_;anchorZ_=motionZ_;}
      if(!window_.add(red,ir)){finish(ppg::Failure::Signal,now);return;}
      inc(diag_.accepted);diag_.longest=std::max<uint16_t>(diag_.longest,uint16_t(window_.count()));
      v_.progressPct=uint8_t(window_.count()*100u/ppg::WristWindow::Samples);
      v_.signal=watchy::mite::Signal::Good;
      if(window_.count()==ppg::WristWindow::Samples){
        // The sample rate is register-derived (50 SPS); also reject gross timing mismatch.
        const uint32_t dt=now-windowAt_;
        if(dt<9400||dt>10600){finish(ppg::Failure::Timing,now);return;}
        if(!maxStop()){finish(ppg::Failure::Driver,now);return;}
        diag_.irQuiet=irMotionQuiet_;
        pending_=window_.estimate(diag_.quality,diag_.detail,manual_,irMotionQuiet_);
        finish(pending_.heartRateValid&&(pending_.ratioValid||manual_)?ppg::Failure::None:ppg::Failure::Signal,now);return;
      }
    }
  }
};
}
