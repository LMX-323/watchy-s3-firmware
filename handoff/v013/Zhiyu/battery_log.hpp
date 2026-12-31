#pragma once
#include "battery_observation.hpp"
#include <stdint.h>
namespace lab { namespace batlog {
// Bounded observation only. Never controls charge/discharge, display, radio,
// wake timers or power rails; RTC loss on actual power-off is expected.
constexpr uint32_t Magic=0x424c4731u,MaxAge=7200,AwakeAge=900,ArmWait=900;
constexpr unsigned Capacity=48;
enum class Profile:uint8_t {Natural,Awake,Cpu};
inline const char* profileName(Profile p){return p==Profile::Cpu?"cpu-test":p==Profile::Awake?"idle-awake":"ordinary-sleep";}
enum class State:uint8_t {Empty,Armed,Running,Stopped};
enum class End:uint8_t {None,User,Usb,Load,Time,Full,Limit,ReadAbort,Charge,CalibratedLow,Reset};
enum Flag:uint8_t {MvValid=1,RawValid=2,RailSuspect=4,ChargeKnown=8,Charging=16,UsbBlocked=32,Calibrated=64};
struct Sample {uint16_t mvMin,mvMedian,mvMax,rawMin,rawMedian,rawMax;int8_t charge;uint8_t flags;uint16_t cellMv;};
struct Row {uint32_t epoch,awakeSec,deepSec;Sample sample;uint16_t ownerMask,reserved;};
struct Journal {uint32_t magic,checksum,complement,sequence,armedEpoch,startEpoch,endEpoch;State state;End why;uint8_t minutes,count;Profile profile;uint8_t reserved;Row rows[Capacity];};
static_assert(sizeof(Journal)<=1700,"RTC log memory bounded");
inline const char* reason(End e){switch(e){case End::User:return "manual";case End::Usb:return "usb-host-or-recent-rx";case End::Load:return "load-or-guard-changed";case End::Time:return "time-invalid";case End::Full:return "capacity";case End::Limit:return "time-limit";case End::ReadAbort:return "sample-aborted";case End::Charge:return "known-charging";case End::CalibratedLow:return "calibrated-low";case End::Reset:return "warm-reset";default:return "none";}}
inline uint32_t hash(const Journal& j){using battery::mix;uint32_t h=mix(2166136261u,Magic);for(uint32_t v:{j.sequence,j.armedEpoch,j.startEpoch,j.endEpoch,uint32_t(j.state),uint32_t(j.why),uint32_t(j.minutes),uint32_t(j.count),uint32_t(j.profile),uint32_t(j.reserved)})h=mix(h,v);
 for(unsigned i=0;i<j.count&&i<Capacity;i++){const auto&r=j.rows[i];const auto&s=r.sample;for(uint32_t v:{r.epoch,r.awakeSec,r.deepSec,uint32_t(s.mvMin),uint32_t(s.mvMedian),uint32_t(s.mvMax),uint32_t(s.rawMin),uint32_t(s.rawMedian),uint32_t(s.rawMax),uint32_t(uint8_t(s.charge)),uint32_t(s.flags),uint32_t(s.cellMv),uint32_t(r.ownerMask),uint32_t(r.reserved)})h=mix(h,v);}return h;}
inline bool interval(uint8_t m){return m==1||m==5||m==15;}
inline bool coherent(const Journal& j,uint64_t epoch){
 if(!battery::validEpoch(epoch)||j.magic!=Magic||j.count>Capacity||j.profile>Profile::Cpu||j.reserved||!interval(j.minutes)||j.state<State::Armed||j.state>State::Stopped||j.why>End::Reset||j.checksum!=hash(j)||j.complement!=~j.checksum||!battery::validEpoch(j.armedEpoch)||j.armedEpoch>epoch)return false;
 if((j.state==State::Stopped)!=(j.why!=End::None)||(j.state==State::Armed&&(j.count||j.startEpoch))||(j.state==State::Running&&(!j.count||!j.startEpoch))||(j.state==State::Stopped?!j.endEpoch:j.endEpoch!=0))return false;
 if(j.startEpoch&&(!battery::validEpoch(j.startEpoch)||j.startEpoch<j.armedEpoch||j.startEpoch>epoch))return false;
 if(j.endEpoch&&(j.endEpoch<j.armedEpoch||j.endEpoch>epoch))return false;
 uint32_t prev=0;for(unsigned i=0;i<j.count;i++){const Row&r=j.rows[i];const auto&s=r.sample;if(!j.startEpoch||r.epoch<j.startEpoch||r.epoch>epoch||(prev&&(r.epoch<prev||r.epoch-prev<uint32_t(j.minutes)*60))||(j.endEpoch&&r.epoch>j.endEpoch)||s.charge<-1||s.charge>1||(s.flags&UsbBlocked))return false;prev=r.epoch;}return true;
}
class Recorder {
 Journal& j_;uint32_t awakeStartMs_=0;
 void seal(){j_.magic=0;j_.checksum=hash(j_);j_.complement=~j_.checksum;j_.magic=Magic;}
 public:
 explicit Recorder(Journal& j):j_(j){}
 void clear(){j_.magic=0;j_=Journal{};}
 bool restore(bool deep,bool warm,uint32_t seq,uint64_t epoch){if(!coherent(j_,epoch)||(!deep&&!warm)||(deep&&(!seq||seq!=j_.sequence))){clear();return false;}if((warm||j_.profile==Profile::Cpu||(j_.profile==Profile::Awake&&j_.state==State::Running))&&active())stop(End::Reset,epoch);return true;}
 const Journal& journal()const{return j_;}
 bool active()const{return j_.magic==Magic&&(j_.state==State::Armed||j_.state==State::Running);}
 bool preventSleep()const{return active()&&j_.profile!=Profile::Natural&&j_.state==State::Running;}
 unsigned limitMinutes()const{return (j_.profile!=Profile::Natural?AwakeAge:MaxAge)/60;}
 bool arm(uint8_t m,uint64_t epoch,Profile profile=Profile::Natural){if(j_.magic==Magic||!interval(m)||profile>Profile::Cpu||!battery::validEpoch(epoch))return false;clear();j_.armedEpoch=uint32_t(epoch);j_.state=State::Armed;j_.minutes=m;j_.profile=profile;seal();return true;}
 void stop(End why,uint64_t epoch){if(!active())return;j_.magic=0;j_.state=State::Stopped;j_.why=why;const uint32_t minEnd=j_.count?j_.rows[j_.count-1].epoch:j_.armedEpoch;j_.endEpoch=battery::validEpoch(epoch)&&epoch>=minEnd?uint32_t(epoch):minEnd;seal();}
 void checkpoint(uint32_t seq){if(j_.magic==Magic){j_.magic=0;j_.sequence=seq;seal();}}
 // usbClear is host/RX guard, NOT a physical cable/charging sensor. The
 // operator must physically disconnect from all charge sources before ARM run.
 bool due(uint64_t epoch,bool usbClear,bool loadOK,bool healthyIdle,uint32_t nowMs=0){
   if(!active())return false;
   if(!battery::validEpoch(epoch)||epoch<j_.armedEpoch||(j_.count&&epoch<j_.rows[j_.count-1].epoch)){stop(End::Time,epoch);return false;}
   if(!loadOK){stop(End::Load,epoch);return false;}
   if(j_.state==State::Armed&&epoch-j_.armedEpoch>=ArmWait){stop(End::Limit,epoch);return false;}
   if(j_.state==State::Running){if(!usbClear){stop(End::Usb,epoch);return false;}if(epoch-j_.startEpoch>=uint32_t(limitMinutes())*60||(preventSleep()&&uint32_t(nowMs-awakeStartMs_)>=AwakeAge*1000u)){stop(End::Limit,epoch);return false;}}
   return usbClear&&healthyIdle&&(!j_.count||epoch-j_.rows[j_.count-1].epoch>=uint32_t(j_.minutes)*60);
 }
 bool append(Row r,uint32_t nowMs=0){if(!active()||j_.count>=Capacity||!battery::validEpoch(r.epoch)||r.epoch<j_.armedEpoch||(j_.count&&(r.epoch<j_.rows[j_.count-1].epoch||r.epoch-j_.rows[j_.count-1].epoch<uint32_t(j_.minutes)*60))||(r.sample.flags&UsbBlocked))return false;
   if(r.sample.flags&Charging){stop(End::Charge,r.epoch);return false;}
   j_.magic=0;if(!j_.count){j_.startEpoch=r.epoch;j_.state=State::Running;awakeStartMs_=nowMs;}j_.rows[j_.count++]=r;seal();
   if((r.sample.flags&Calibrated)&&r.sample.cellMv&&r.sample.cellMv<=3200)stop(End::CalibratedLow,r.epoch);else if(j_.count==Capacity)stop(End::Full,r.epoch);return true;
 }
};
}}
