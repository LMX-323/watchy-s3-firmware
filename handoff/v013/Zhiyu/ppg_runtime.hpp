#pragma once
#include "health.hpp"
#include "ppg_quality.hpp"
#include "ppg_motion_gate.hpp"
#include "ui/mite_inspired/mite_ui.hpp"
#include <cstdint>
#include <algorithm>
#ifdef WATCHY_PPG_D8B_LITE
#include "ppg_d8b_acquisition.hpp"
#endif
#ifdef WATCHY_PPG_CAPTURE
#include "ppg_capture.hpp"
#endif
namespace lab {
struct PpgRetained{uint32_t armed,complement;};
namespace ppg {
constexpr uint32_t Armed=0x50475031u;
constexpr uint8_t Address=0x57,Part=0x15,Mode=0x09,LedRed=0x0c,LedIr=0x0d;
enum class Failure:uint8_t{None,Unavailable,LowBattery,Motion,Driver,Contact,Signal,Timing,Timeout,Cancelled,StopUnverified};
enum class AdcChoice:uint8_t{Auto,Fixed8,Fixed4,Vendor400Avg8,Vendor400Raw,Compare200Avg4,Compare50Raw,Compare200Low,Compare200Low4k,Compare200Low2k};
enum class Purpose:uint8_t{LegacyDiagnostic,Finger,WristBackground,WristTrial};
// Failure enum/number stays unchanged; detail distinguishes Timing and bus faults.
enum class TimingDetail:uint8_t{None,PollLate,Ambient,PowerReady,Overflow,Pointer,FullAmbiguous,Backlog,NoData,WindowShort,WindowLong,StatusRead,PointerRead,FifoRead,ProvisionalShort,ProvisionalLong};
enum class WindowBreak:uint8_t{Motion,Optical,Settling};
struct Diagnostics{
 uint16_t motionMissing=0,motionGate=0,lowRed=0,lowIr=0,highRed=0,highIr=0,accepted=0,windowResets=0,longest=0;
 uint8_t gainChanged=0,adcConfig=0x43;Quality quality=Quality::NotRun;
 QualityDetail detail{};bool irQuiet=false;AdcChoice adcChoice=AdcChoice::Auto;
 uint16_t motionSamples=0,motionReadFailure=0,motionAge=0,motionGap=0,motionGapObserved=0,motionClock=0,motionMagnitude=0,motionDelta=0,motionImplausible=0,motionUnsettled=0;
 uint16_t resetMotion=0,resetOptical=0,discardedMotion=0,fifoEmpty=0,fifoCatchup=0;
 uint16_t maxMotionGap=0,maxLoopGap=0,maxPollGap=0;
 uint8_t fifoMax=0;TimingDetail timing=TimingDetail::None;
 uint8_t settleChecks=0,settleRejects=0,settleRestarts=0;ProvisionalTrend lastSettle{},lastSettleRejected{};
 bool settlingManual=false,fingerProfile=false,configVerified=false;
 uint8_t fifoConfig=0,redCurrent=0,irCurrent=0;
#ifdef WATCHY_PPG_D8B_LITE
 uint8_t d8bReason=0;uint16_t d8bAligned=0;float d8bMeasuredHz=0;
#endif
};
}
// Driver owns only MAX30102. Step owner handles BMA422 motion on same serial bus.
// No samples leave RAM; no networking, TF/NVS, or medical claims.
template<class Bus,class Motion>
class PpgRuntime{
  Bus& bus_;Motion& motion_;PpgRetained& retained_;
  ppg::WristWindow window_{};
#ifdef WATCHY_PPG_D8B_LITE
  static_assert(ppg::D8bAcquisition::TargetPairs==ppg::WristWindow::Samples,"D8B raw optical window matches original R owner");
  ppg::D8bAcquisition d8b_{};
  bool rawOxygenMotionOK_=true; // strict independent original-window R gate only
#endif
  ppg::Diagnostics diag_{};
#ifdef WATCHY_PPG_CAPTURE
  ppgcap::Capture capture_{};
#endif
  uint8_t weakStreak_=0;bool gainDone_=false,manual_=false;
  ppg::MotionGate motionGate_{};ppg::WristStillness wristStill_{};ppg::Low4kMotion lowMotion_{};
  watchy::mite::HealthView v_{};
  watchy::health::Estimate pending_{};uint8_t pendingReference_=0;
  ppg::Failure failure_=ppg::Failure::None;
  ppg::Purpose purpose_=ppg::Purpose::LegacyDiagnostic;
  bool wristBackground()const{return purpose_==ppg::Purpose::WristBackground;}
  bool wristEstimator()const{return wristBackground()||purpose_==ppg::Purpose::WristTrial;}
  bool d8bBackground()const{
#ifdef WATCHY_PPG_D8B_LITE
    return wristBackground();
#else
    return false;
#endif
  }
  bool active_=false,maxTouched_=false,motionTouched_=false,unsafe_=false;
  uint32_t start_=0,lastPoll_=0,lastData_=0,lastMotion_=0,result_=0,windowAt_=0,lastLoop_=0;
  bool seenMotion_=false,firstPoll_=true,firstLoop_=true,irMotionQuiet_=true,dropAfterMotion_=true,warmupFlush_=true,warmFrameSubmitted_=false;
  int16_t motionX_=0,motionY_=0,motionZ_=0,anchorX_=0,anchorY_=0,anchorZ_=0;
  uint16_t ratio_=0;
  static constexpr uint32_t LimitMs=20000,FreshMs=60000;
  static constexpr uint32_t MinSample=12000,MaxSample=240000;
  static constexpr uint8_t AdcDefault=0x43,AdcHighGain=0x23,LedCurrent=0x26;
  // High-current fingertip and separately authorized diagnostic profiles.
  // 400 physical samples/s, 8:1 FIFO
  // average preserves the 50-pair/s bounded recorder/estimator. No 400Hz raw claim.
  static constexpr uint8_t VendorAdc=0x6f,VendorFIFO=0x60,VendorRed=90,VendorIr=80;
  bool low2k()const{return diag_.adcConfig==0x0b;}
  bool low4k()const{return diag_.adcConfig==0x2b||low2k();}
  bool compare200()const{return diag_.adcChoice==ppg::AdcChoice::Compare200Avg4||diag_.adcChoice==ppg::AdcChoice::Compare200Low||diag_.adcChoice==ppg::AdcChoice::Compare200Low4k||low2k();}
  bool compare50()const{return diag_.adcChoice==ppg::AdcChoice::Compare50Raw;}
  bool vendor()const{return diag_.adcChoice==ppg::AdcChoice::Vendor400Avg8||rawVendor()||compare200()||compare50();}
  bool rawVendor()const{return diag_.adcChoice==ppg::AdcChoice::Vendor400Raw;}
  static void inc(uint16_t& x){if(x!=UINT16_MAX)++x;}
  static void maxGap(uint16_t& x,uint32_t gap){x=std::max(x,uint16_t(std::min(gap,uint32_t(UINT16_MAX))));}
  void timing(ppg::TimingDetail d,uint32_t now,ppg::Failure failure=ppg::Failure::Timing){diag_.timing=d;finish(failure,now);}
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
    const bool high=(diag_.fingerProfile||vendor()||wristBackground())&&diag_.adcChoice!=ppg::AdcChoice::Compare200Low&&!low4k();
    const uint8_t fifo=(compare200()||wristBackground()||low4k())?0x40:high&&!rawVendor()&&!compare50()?VendorFIFO:0,red=low2k()?0x18:high?VendorRed:LedCurrent,ir=low2k()?0x18:high?VendorIr:LedCurrent;
    diag_.fifoConfig=fifo;diag_.redCurrent=red;diag_.irCurrent=ir;
    diag_.configVerified=wr(2,0)&&wr(3,0)&&wr(4,0)&&wr(5,0)&&wr(6,0)&&wr(8,fifo)&&
      wr(0x0a,diag_.adcConfig)&&wr(ppg::LedRed,red)&&wr(ppg::LedIr,ir)&&read(0,status,2)&&
      wr(ppg::Mode,3)&&check(ppg::Mode,3)&&check(0x0a,diag_.adcConfig)&&check(8,fifo)&&check(ppg::LedRed,red)&&check(ppg::LedIr,ir);
    return diag_.configVerified;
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
  void clearWindow(ppg::WindowBreak reason=ppg::WindowBreak::Motion){
#ifdef WATCHY_PPG_CAPTURE
    if(reason==ppg::WindowBreak::Motion)capture_.motionBreak();
#endif
    if(window_.count()){
      inc(diag_.windowResets);
      if(reason==ppg::WindowBreak::Motion)inc(diag_.resetMotion);
      else if(reason==ppg::WindowBreak::Optical)inc(diag_.resetOptical);
      window_.clear();
    }
    windowAt_=0;v_.progressPct=0;irMotionQuiet_=true;wristStill_.reset();lowMotion_.reset();
    if(reason==ppg::WindowBreak::Motion)dropAfterMotion_=true;
  }
  void clearResult(){v_.sampleFresh=v_.heartRateValid=v_.spo2Valid=false;v_.bpm=v_.spo2Pct=v_.spo2ReferencePct=0;v_.oxygenReference=watchy::mite::OxygenReference::None;ratio_=0;v_.ratioMilli=0;}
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
      // The separately labeled experimental number is never spo2Valid.
      ratio_=pending_.ratioValid?pending_.ratioMilli:0;v_.ratioMilli=ratio_;
      if(ratio_&&pendingReference_&&diag_.configVerified){
        if(purpose_==ppg::Purpose::Finger&&manual_&&diag_.adcConfig==0x2b&&diag_.fifoConfig==0x40&&diag_.redCurrent==0x26&&diag_.irCurrent==0x26){
          v_.spo2ReferencePct=pendingReference_;
          v_.oxygenReference=watchy::mite::OxygenReference::FingerComparison;
        }else if(wristEstimator()){
          v_.spo2ReferencePct=pendingReference_;
          v_.oxygenReference=watchy::mite::OxygenReference::WristUncalibrated;
        }
      }
      result_=now;
    }else{
      v_.phase=reason==ppg::Failure::Cancelled&&done?watchy::mite::HealthPhase::Off:watchy::mite::HealthPhase::Fault;
      v_.signal=watchy::mite::Signal::Poor;
    }
#ifdef WATCHY_PPG_CAPTURE
    ppgcap::Meta m{};m.failure=uint8_t(failure_);m.quality=uint8_t(diag_.quality);
    m.stage=uint8_t(diag_.detail.stage);m.timing=uint8_t(diag_.timing);m.accepted=diag_.accepted;
    m.longest=diag_.longest;m.resets=diag_.windowResets;m.settlingRestarts=diag_.settleRestarts;
    m.quiet=diag_.irQuiet;m.bpm=v_.heartRateValid?v_.bpm:0;m.ratio=ratio_;
    capture_.finish(now,done,m);
#endif
    pending_={};pendingReference_=0;v_.manualStartAllowed=false;
#ifdef WATCHY_PPG_D8B_LITE
    d8b_.reset();rawOxygenMotionOK_=true;
#endif
  }
  static uint32_t unpack(const uint8_t*p){return ((uint32_t(p[0])<<16)|(uint32_t(p[1])<<8)|p[2])&0x3ffffu;}
public:
  PpgRuntime(Bus& bus,Motion& motion,PpgRetained& retained):bus_(bus),motion_(motion),retained_(retained){}
  const watchy::mite::HealthView& view()const{return v_;}
  ppg::Failure failure()const{return failure_;}
  const ppg::Diagnostics& diagnostics()const{return diag_;}
#ifdef WATCHY_PPG_CAPTURE
  ppgcap::Capture& capture(){return capture_;}
  void captureService(uint32_t now,bool usb){capture_.service(now,usb);}
#endif
  uint16_t ratioMilli()const{return ratio_;}
  bool awakeRequired()const{return active_||unsafe_;}
  bool active()const{return active_;}
  // At most one initial warming hint; display completion continues through
  // panel.tick. All in-acquisition intermediate redraws wait for terminal state.
  bool frameAllowed(uint32_t now)const{return !active_||(manual_&&!warmFrameSubmitted_&&uint32_t(now-start_)<1500);}
  void frameSubmitted(){if(active_)warmFrameSubmitted_=true;}
  void discardResult(){if(!awakeRequired()){clearResult();v_.phase=watchy::mite::HealthPhase::Off;v_.signal=watchy::mite::Signal::Unknown;}}
  // No boot scan; recover only if our previous MCU instance exposed this sensor.
  void recover(uint32_t now){
    if(retained_.armed!=ppg::Armed||retained_.complement!=~ppg::Armed)return;
    if(!identify()){unsafe_=true;v_.stopRequired=true;failure_=ppg::Failure::StopUnverified;v_.phase=watchy::mite::HealthPhase::Fault;return;}
    maxTouched_=true;finish(ppg::Failure::Cancelled,now);
  }
  void availability(bool canStart){v_.manualStartAllowed=canStart&&!awakeRequired();}
  bool start(uint32_t now,bool allowed,bool manual=false,ppg::AdcChoice adc=ppg::AdcChoice::Auto,ppg::Purpose purpose=ppg::Purpose::LegacyDiagnostic){
    if((purpose==ppg::Purpose::WristBackground&&(manual||adc!=ppg::AdcChoice::Auto))||(purpose==ppg::Purpose::Finger&&!manual)||
       (purpose==ppg::Purpose::WristTrial&&(!manual||(adc!=ppg::AdcChoice::Compare200Avg4&&adc!=ppg::AdcChoice::Compare200Low4k&&adc!=ppg::AdcChoice::Compare200Low2k)))||
       unsigned(purpose)>unsigned(ppg::Purpose::WristTrial)||(adc==ppg::AdcChoice::Compare200Low2k&&purpose!=ppg::Purpose::WristTrial&&purpose!=ppg::Purpose::Finger))return false;
    if(awakeRequired()||!allowed||(!manual&&adc!=ppg::AdcChoice::Auto)||
       (adc!=ppg::AdcChoice::Auto&&adc!=ppg::AdcChoice::Fixed8&&adc!=ppg::AdcChoice::Fixed4&&adc!=ppg::AdcChoice::Vendor400Avg8&&adc!=ppg::AdcChoice::Vendor400Raw&&adc!=ppg::AdcChoice::Compare200Avg4&&adc!=ppg::AdcChoice::Compare50Raw&&adc!=ppg::AdcChoice::Compare200Low&&adc!=ppg::AdcChoice::Compare200Low4k&&adc!=ppg::AdcChoice::Compare200Low2k))return false;
    if(adc==ppg::AdcChoice::Vendor400Avg8||adc==ppg::AdcChoice::Vendor400Raw||adc==ppg::AdcChoice::Compare200Avg4||adc==ppg::AdcChoice::Compare50Raw||adc==ppg::AdcChoice::Compare200Low||adc==ppg::AdcChoice::Compare200Low4k||adc==ppg::AdcChoice::Compare200Low2k){
#if defined(WATCHY_PPG_CAPTURE) && defined(WATCHY_PPG_BATCH)
      if(!capture_.batchArmed()||capture_.raw()!=(adc==ppg::AdcChoice::Vendor400Raw))return false;
      if(adc==ppg::AdcChoice::Compare200Low2k&&capture_.meta().label!=(purpose==ppg::Purpose::Finger?ppgcap::Label::Fingertip:ppgcap::Label::Wrist))return false;
#else
      return false;
#endif
    }
    clearResult();clearWindow();pendingReference_=0;diag_={};diag_.adcChoice=adc;diag_.settlingManual=manual;
#ifdef WATCHY_PPG_D8B_LITE
    d8b_.reset();rawOxygenMotionOK_=true;
#endif
    // Matched fingertip comparison: 7.6mA/4096nA/200SPS average 4.
    // Wrist: requested 4.8mA/2048nA/200SPS average 4, independent estimator.
    // D8B-lite is explicitly selected by the release build. Legacy research
    // fixtures without that flag retain their older isolated estimator.
    // Fixed diagnostic profiles retain their original electrical settings.
    diag_.fingerProfile=purpose==ppg::Purpose::Finger&&adc==ppg::AdcChoice::Auto;
    diag_.adcConfig=(adc==ppg::AdcChoice::Compare200Low2k||purpose==ppg::Purpose::WristBackground)?0x0b:(adc==ppg::AdcChoice::Compare200Low4k||diag_.fingerProfile)?0x2b:compare200()?0x6b:compare50()?0x63:(vendor()||diag_.fingerProfile)?VendorAdc:(adc==ppg::AdcChoice::Fixed4?AdcHighGain:AdcDefault);
    weakStreak_=0;gainDone_=diag_.fingerProfile||purpose==ppg::Purpose::WristBackground||adc!=ppg::AdcChoice::Auto;manual_=manual;purpose_=purpose;motionGate_.reset();seenMotion_=false;firstPoll_=firstLoop_=true;dropAfterMotion_=warmupFlush_=true;warmFrameSubmitted_=false;
#ifdef WATCHY_PPG_CAPTURE
    capture_.begin(now,manual);
#endif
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
    if(uint32_t(now-start_)>=(wristBackground()?14000u:vendor()?15000u:LimitMs)){finish(ppg::Failure::Timeout,now);return;}
    if(!firstLoop_)maxGap(diag_.maxLoopGap,uint32_t(now-lastLoop_));
    firstLoop_=false;lastLoop_=now;
    const uint32_t pollGap=now-lastPoll_;
    const bool due=pollGap>=(rawVendor()?5u:10u); // same awake loop; no new task/timer or sensor rate
    if(due&&!firstPoll_){
      maxGap(diag_.maxPollGap,pollGap);
      if(pollGap>(rawVendor()?55u:120u)){timing(ppg::TimingDetail::PollLate,now);return;}
    }
    // Service the 25Hz accelerometer on every existing awake-loop call.
    // StepRuntime already limits DRDY retry to >=6ms and successful reads
    // to >=27ms. Never synthesize an intermediate or duplicate sample.
    int16_t x=0,y=0,z=0;uint32_t at=0;
    const bool readMotion=motion_.motionRead(x,y,z,at);
    const bool mv=readMotion&&(uint32_t(now-at)<=60||uint32_t(at-now)<=10)&&uint32_t(at-start_)<=uint32_t(now-start_)+10;
#ifdef WATCHY_PPG_CAPTURE
    if(capture_.offline())capture_.addMotion(now,readMotion,mv,at,x,y,z);
#endif
    if(!readMotion)inc(diag_.motionReadFailure);else if(!mv)inc(diag_.motionAge);
    if(mv&&(!seenMotion_||lastMotion_!=at)){
      inc(diag_.motionSamples);
      if(seenMotion_&&uint32_t(at-start_)>=uint32_t(lastMotion_-start_)){
        const uint32_t gap=at-lastMotion_;maxGap(diag_.maxMotionGap,gap);if(gap>60)inc(diag_.motionGapObserved);
      }
      watchy::health::AccelSample a{uint64_t(uint32_t(at-start_)),x,y,z};
      if(window_.count()){
        const int change=std::abs(int(x)-motionX_)+std::abs(int(y)-motionY_)+std::abs(int(z)-motionZ_);
        const int total=std::abs(int(x)-anchorX_)+std::abs(int(y)-anchorY_)+std::abs(int(z)-anchorZ_);
        if(change>25||total>75)irMotionQuiet_=false;
        if(wristEstimator())wristStill_.add(unsigned(change),unsigned(total));
        if(low4k())lowMotion_.add(unsigned(change),unsigned(total),uint32_t(at-start_),x,y,z);
      }
      motionX_=x;motionY_=y;motionZ_=z;
#ifdef WATCHY_PPG_D8B_LITE
      if(d8bBackground()){
        const int64_t magnitude=int64_t(x)*x+int64_t(y)*y+int64_t(z)*z;
        if(magnitude<90000||magnitude>12250000){
          inc(diag_.motionImplausible);diag_.d8bReason=uint8_t(ppg::D8bAcqReason::MotionRange);finish(ppg::Failure::Motion,now);return;
        }
        if(!d8b_.addMotion(uint32_t(at-start_),x,y,z)){
          diag_.d8bReason=uint8_t(d8b_.reason());finish(ppg::Failure::Motion,now);return;
        }
      }
#endif
      if(!motionGate_.update(a)){
        switch(motionGate_.issue()){
        case ppg::MotionIssue::Implausible:inc(diag_.motionImplausible);break;
        case ppg::MotionIssue::Clock:inc(diag_.motionClock);break;
        case ppg::MotionIssue::Interval:inc(diag_.motionGap);break;
        case ppg::MotionIssue::Magnitude:inc(diag_.motionMagnitude);break;
        case ppg::MotionIssue::Delta:inc(diag_.motionDelta);break;
        default:break;
        }
#ifdef WATCHY_PPG_D8B_LITE
        if(d8bBackground()){if(window_.count())rawOxygenMotionOK_=false;}
        else
#endif
        clearWindow();
      }
      seenMotion_=true;lastMotion_=at;
    }else if(!mv){
      motionGate_.reset();
      if(!d8bBackground())clearWindow();
      else if(window_.count()||uint32_t(now-start_)>=2000){inc(diag_.motionMissing);finish(ppg::Failure::Motion,now);return;}
    }
    // D8B-lite uses measured continuous valid motion as a soft nuisance
    // feature; the old stationary magnitude/delta/anchor gate remains an
    // independent stricter raw-oxygen check, never a D8B HR veto.
    const bool quiet=mv&&motionGate_.stableAt(uint32_t(now-start_));
    const bool steady=d8bBackground()?mv:quiet;
#ifdef WATCHY_PPG_D8B_LITE
    if(d8bBackground()&&window_.count()&&!quiet)rawOxygenMotionOK_=false;
#endif
    if(!steady&&!d8bBackground()){weakStreak_=0;clearWindow();v_.signal=watchy::mite::Signal::Poor;}
    if(wristBackground()&&!d8bBackground()&&uint32_t(now-start_)>=2000&&(!steady||diag_.windowResets||(low4k()?lowMotion_.failed(true):wristStill_.failed()))){finish(ppg::Failure::Motion,now);return;}
    if(!due)return;
    if(!mv)inc(diag_.motionMissing);
    if(!steady){inc(diag_.motionGate);if(mv)inc(diag_.motionUnsettled);}
    if(firstPoll_)lastData_=now; // setup grace only; session limit unchanged
    lastPoll_=now;firstPoll_=false;
    uint8_t status[2]{},ptr[3]{};
    if(!read(0,status,2)){timing(ppg::TimingDetail::StatusRead,now,ppg::Failure::Driver);return;}
    if(!read(4,ptr,3)){timing(ppg::TimingDetail::PointerRead,now,ppg::Failure::Driver);return;}
    if(status[0]&0x20u){timing(ppg::TimingDetail::Ambient,now);return;}
    if(status[0]&0x01u){timing(ppg::TimingDetail::PowerReady,now);return;}
    if(ptr[1]!=0){timing(ppg::TimingDetail::Overflow,now);return;}
    if(ptr[0]>31||ptr[2]>31){timing(ppg::TimingDetail::Pointer,now);return;}
    const uint8_t n=uint8_t((unsigned(ptr[0])+32u-unsigned(ptr[2]))&31u);
    diag_.fifoMax=std::max(diag_.fifoMax,n);
    if(!n&&(status[0]&0x80u)){timing(ppg::TimingDetail::FullAmbiguous,now);return;}
    if(n>(rawVendor()?24:6)){timing(ppg::TimingDetail::Backlog,now);return;}
    const bool warming=uint32_t(now-start_)<2000;
    // Drain and discard the first batch after re-establishing stable motion
    // or exiting warmup. No pre-motion/pre-gain/old FIFO pair may seed a window.
    const bool flush=steady&&(dropAfterMotion_||(!warming&&warmupFlush_));
    if(steady){dropAfterMotion_=false;if(!warming)warmupFlush_=false;}
    if(!n){inc(diag_.fifoEmpty);if(uint32_t(now-lastData_)>100)timing(ppg::TimingDetail::NoData,now);return;}
    lastData_=now;
#if defined(WATCHY_PPG_CAPTURE) && defined(WATCHY_PPG_BATCH)
    // Raw engineering capture only. Drain actual FIFO pairs irrespective of
    // motion and contact; retain time and quality flags, publish no estimate.
    if(rawVendor()){
      for(uint8_t j=0;j<n;){uint8_t b[24]{};const uint8_t take=std::min<uint8_t>(4,n-j);
        if(!read(7,b,size_t(take)*6)){timing(ppg::TimingDetail::FifoRead,now,ppg::Failure::Driver);return;}
        for(uint8_t k=0;k<take;++k)if(!capture_.addRaw(unpack(b+6*k),unpack(b+6*k+3),now,j+k,n,mv,steady)){timing(ppg::TimingDetail::Backlog,now);return;}
        j+=take;
      }
      v_.phase=watchy::mite::HealthPhase::Measuring;v_.progressPct=uint8_t(std::min<uint32_t>(99u,uint32_t(now-start_)/150u));return;
    }
#endif
    // Drain the entire validated <=6 backlog in <=4-pair transactions.
    // The actual shared I2C owner limits a read transaction to 24 bytes.
    uint8_t bytes[36]{};
    const uint8_t first=std::min<uint8_t>(n,4);
    if(!read(7,bytes,size_t(first)*6)){timing(ppg::TimingDetail::FifoRead,now,ppg::Failure::Driver);return;}
#ifdef WATCHY_PPG_CAPTURE
    uint16_t traceIndex[6]={UINT16_MAX,UINT16_MAX,UINT16_MAX,UINT16_MAX,UINT16_MAX,UINT16_MAX};
    auto capturePairs=[&](uint8_t from,uint8_t until){
      if(capture_.state()!=ppgcap::State::Recording)return;
      for(uint8_t j=from;j<until;++j){
        const auto r=unpack(bytes+6*j),i=unpack(bytes+6*j+3);
        const bool contact=r>=MinSample&&r<=MaxSample&&i>=MinSample&&i<=MaxSample;
        const uint8_t flags=uint8_t((mv?ppgcap::MotionValid:0)|(steady?ppgcap::Steady:0)|
            (flush?ppgcap::Flush:0)|(warming?ppgcap::Warming:0)|(contact?ppgcap::Contact:0));
        traceIndex[j]=capture_.add(r,i,now,j,n,diag_.adcConfig,flags);
      }
    };
    capturePairs(0,first); // also retain a successfully acquired partial batch if second read fails
#endif
    if(n>first){
      inc(diag_.fifoCatchup);
      if(!read(7,bytes+size_t(first)*6,size_t(n-first)*6)){timing(ppg::TimingDetail::FifoRead,now,ppg::Failure::Driver);return;}
#ifdef WATCHY_PPG_CAPTURE
      capturePairs(first,n);
#endif
    }
#ifdef WATCHY_PPG_CAPTURE
    for(uint8_t j=0;j<n;++j)capture_.complete(traceIndex[j]);
#endif
    const uint8_t take=n;
    if(!steady||flush){for(uint8_t j=0;j<take;++j)inc(diag_.discardedMotion);return;}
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
            diag_.gainChanged=1;diag_.adcConfig=AdcHighGain;lastData_=now;dropAfterMotion_=true;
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
        if(wristBackground()){finish(ppg::Failure::Contact,now);return;}
        clearWindow(ppg::WindowBreak::Optical);v_.signal=watchy::mite::Signal::Poor;continue;
      }
      if(!window_.count()){windowAt_=now;irMotionQuiet_=true;wristStill_.reset();lowMotion_.reset();anchorX_=motionX_;anchorY_=motionY_;anchorZ_=motionZ_;
#ifdef WATCHY_PPG_D8B_LITE
        if(d8bBackground())rawOxygenMotionOK_=quiet;
#endif
      }
#ifdef WATCHY_PPG_D8B_LITE
      if(d8bBackground()&&!d8b_.addPair(red,ir,uint32_t(now-start_),j,n)){diag_.d8bReason=uint8_t(d8b_.reason());timing(ppg::TimingDetail::WindowLong,now);return;}
#endif
      if(!window_.add(red,ir)){finish(ppg::Failure::Signal,now);return;}
#ifdef WATCHY_PPG_CAPTURE
      capture_.admitted(traceIndex[j],uint16_t(window_.count()),irMotionQuiet_);
#endif
      inc(diag_.accepted);diag_.longest=std::max<uint16_t>(diag_.longest,uint16_t(window_.count()));
      v_.progressPct=uint8_t(window_.count()*100u/ppg::WristWindow::Samples);
      v_.signal=watchy::mite::Signal::Good;
      if(manual_&&window_.count()==ppg::WristWindow::ProvisionalSamples){
        // Only manual sessions may discard an unstable initial prefix once.
        // No detrend rescue, no shorter window; first accepted sample after a
        // restart gets a new time/quiet-motion anchor. Existing time gate stays.
        const uint32_t elapsed=now-windowAt_;
        if(elapsed<3740||elapsed>4260){timing(elapsed<3740?ppg::TimingDetail::ProvisionalShort:ppg::TimingDetail::ProvisionalLong,now);return;}
        ++diag_.settleChecks;diag_.lastSettle=window_.provisionalTrend();
        if(diag_.lastSettle.rejectMask){
          ++diag_.settleRejects;diag_.lastSettleRejected=diag_.lastSettle;
          if(diag_.settleRestarts||uint32_t(now-start_)>=10000){
            diag_.quality=ppg::Quality::Drift;diag_.detail.stage=ppg::QualityStage::Provisional;
            finish(ppg::Failure::Signal,now);return;
          }
          ++diag_.settleRestarts;clearWindow(ppg::WindowBreak::Settling);v_.signal=watchy::mite::Signal::Poor;
          // Discard remaining pairs in this batch, avoiding timestamps
          // inherited from the rejected window. Next FIFO service starts fresh.
          return;
        }
      }
      if(window_.count()==ppg::WristWindow::Samples){
        // The sample rate is register-derived (50 SPS); also reject gross timing mismatch.
        const uint32_t dt=now-windowAt_;
        if(dt<9400||dt>10600){timing(dt<9400?ppg::TimingDetail::WindowShort:ppg::TimingDetail::WindowLong,now);return;}
        if(!maxStop()){finish(ppg::Failure::Driver,now);return;}
        diag_.irQuiet=irMotionQuiet_;
#ifdef WATCHY_PPG_D8B_LITE
        if(d8bBackground()){
          // LEDs and motion hardware must be stopped and restored before
          // running expensive research software. Stop faults publish nothing.
          if(!motion_.motionStop()){finish(ppg::Failure::Driver,now);return;}
          motionTouched_=false;
          static d8blite::StudentWorkspace student{};
          const bool profile=diag_.configVerified&&diag_.adcConfig==0x0b&&diag_.fifoConfig==0x40&&diag_.redCurrent==0x18&&diag_.irCurrent==0x18;
          const auto out=d8b_.evaluate(student,window_,lowMotion_,profile,true,true);
          student.scrub(); // discard transient normalized/corrected optical and motion scratch
          diag_.d8bReason=uint8_t(out.reason);diag_.d8bAligned=out.alignedPairs;diag_.d8bMeasuredHz=out.measuredHz;
          diag_.irQuiet=rawOxygenMotionOK_&&lowMotion_.eligible(false);
          diag_.quality=out.valid?ppg::Quality::WristApprox:ppg::Quality::Period;
          diag_.detail.stage=out.valid?ppg::QualityStage::Complete:ppg::QualityStage::Period;
          if(out.valid){
            pending_.heartRateValid=true;pending_.bpm=out.bpm;
            // Never send a motion-corrected trace to the oxygen estimator.
            // A valid HR alone does not imply a dual-channel optical R.
            if(diag_.irQuiet&&out.ratioMilli){
              pending_.ratioValid=true;pending_.ratioMilli=out.ratioMilli;
              pendingReference_=out.referencePct;
            }
          }
          finish(out.valid?ppg::Failure::None:ppg::Failure::Signal,now);return;
        }
#endif
        if(wristEstimator()){
          // Keep coarse HR unchanged; optical R has a separate stringent gate.
          diag_.irQuiet=low4k()?lowMotion_.eligible(true):wristStill_.eligible();
          auto rough=low4k()?window_.estimateApproxLow4k(diag_.irQuiet):window_.estimateApprox(diag_.irQuiet);
          if(low4k()&&rough.valid&&!lowMotion_.independent(rough.candidate,true)){rough={};diag_.irQuiet=false;}
          diag_.quality=rough.valid?ppg::Quality::WristApprox:ppg::Quality::Period;
          diag_.detail.stage=rough.valid?ppg::QualityStage::Complete:ppg::QualityStage::Period;
          if(rough.valid){
            pending_.heartRateValid=true;pending_.bpm=rough.bpm;
            // No R from normalized or corrected motion/spectral waveforms.
            // A stricter independent optical/beat path must pass on the same
            // physical window, with an additional tighter motion test.
            if(low4k()){
              const auto optical=window_.wristOpticalCandidate(rough.bpm);
              if(optical.valid&&lowMotion_.independent(optical.bpm,false)){
                const auto ref=window_.oxygenReference(optical.bpm,optical.ratioMilli);
                if(ref.ratioMilli){
                  pending_.ratioValid=true;pending_.ratioMilli=ref.ratioMilli;
                  pendingReference_=ref.referencePct;
                }
              }
            }
          }
        }else{
          // Application measurement is strict. Legacy diagnostic API preserves
          // the separately authorized historical measurement mode.
          if(low4k()&&purpose_==ppg::Purpose::Finger){
            const auto exact=window_.estimateFingerLow4k();
            diag_.irQuiet=exact.valid&&lowMotion_.independent(exact.bpm,false);
            diag_.quality=ppg::Quality::Period;diag_.detail.stage=ppg::QualityStage::Period;
            if(diag_.irQuiet){pending_.heartRateValid=true;pending_.bpm=exact.bpm;pending_.ratioValid=exact.ratioMilli!=0;pending_.ratioMilli=exact.ratioMilli;
              if(exact.ratioMilli){const auto ref=window_.oxygenReference(exact.bpm,exact.ratioMilli);
                if(ref.ratioMilli){pending_.ratioMilli=ref.ratioMilli;pendingReference_=ref.referencePct;}}
              diag_.quality=pending_.ratioValid?ppg::Quality::Complete:ppg::Quality::HeartOnly;diag_.detail.stage=ppg::QualityStage::Complete;}
          }else{
            const bool weak=manual_&&purpose_==ppg::Purpose::LegacyDiagnostic;
            pending_=window_.estimate(diag_.quality,diag_.detail,weak,irMotionQuiet_);
          }
        }
        finish(pending_.heartRateValid&&(pending_.ratioValid||wristEstimator()||(low4k()&&purpose_==ppg::Purpose::Finger)||(manual_&&purpose_==ppg::Purpose::LegacyDiagnostic))?ppg::Failure::None:ppg::Failure::Signal,now);return;
      }
    }
  }
};
}
