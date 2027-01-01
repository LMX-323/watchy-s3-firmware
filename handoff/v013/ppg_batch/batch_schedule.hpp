#pragma once
#include <cstdint>
namespace lab { namespace ppgbatch {
enum class Phase:uint8_t{Off,Armed,Ready,Sample,Write,Rest,Done,Fault};
enum class Fault:uint8_t{None,Cancelled,Usb,Unsafe, ArmTimeout,SampleTimeout,WriteTimeout,WriteFailed,Schedule,Deadline,Capture};
class Schedule{
 Phase p_=Phase::Off;Fault f_=Fault::None;bool wired_=false;
 uint32_t armed_=0,first_=0,phaseAt_=0;uint8_t round_=0,saved_=0;
 public:
 static constexpr uint32_t Period=60000,Limit=1800000,OpticalDeadline=20500,WriteDeadline=12000,StartGrace=3000,ArmDeadline=120000;
 static constexpr unsigned Rounds=30;
 Phase phase()const{return p_;}Fault fault()const{return f_;}bool wired()const{return wired_;}
 uint8_t round()const{return round_;}uint8_t saved()const{return saved_;}
 bool active()const{return p_>=Phase::Armed&&p_<=Phase::Rest;}
 bool executing()const{return p_>=Phase::Sample&&p_<=Phase::Rest;}
 bool visible()const{return p_!=Phase::Off;}
 uint32_t elapsed(uint32_t now)const{return round_?now-first_:0;}
 bool arm(uint32_t now,bool usb,bool allow,bool wired){if(active()||!usb||!allow)return false;*this=Schedule{};wired_=wired;armed_=phaseAt_=now;p_=wired?Phase::Ready:Phase::Armed;return true;}
 void stop(Fault f){if(active()){p_=Phase::Fault;f_=f;}}
 void dismiss(){if(!active())*this=Schedule{};}
 void observe(uint32_t now,bool usb,bool allowed){
  if(!active())return;
  if(p_==Phase::Armed||p_==Phase::Ready){if(now-armed_>=ArmDeadline){stop(Fault::ArmTimeout);return;}if(p_==Phase::Armed&&!usb){p_=Phase::Ready;return;}if(p_==Phase::Ready&&usb!=wired_){stop(Fault::Usb);return;}return;}
  if(usb!=wired_){stop(Fault::Usb);return;}if(!allowed){stop(Fault::Unsafe);return;}
  if(now-first_>=Limit){stop(Fault::Deadline);return;}
  if(p_==Phase::Sample&&now-phaseAt_>=OpticalDeadline){stop(Fault::SampleTimeout);return;}
  if(p_==Phase::Write&&now-phaseAt_>=WriteDeadline){stop(Fault::WriteTimeout);return;}
  if(p_==Phase::Rest&&now-first_>uint32_t(round_)*Period+StartGrace)stop(Fault::Schedule);
 }
 bool startFirst(uint32_t now,bool usb,bool safe){observe(now,usb,safe);if(p_!=Phase::Ready||usb!=wired_||!safe)return false;first_=phaseAt_=now;round_=1;p_=Phase::Sample;return true;}
 bool due(uint32_t now)const{return p_==Phase::Rest&&round_<Rounds&&now-first_>=uint32_t(round_)*Period&&now-first_<=uint32_t(round_)*Period+StartGrace;}
 bool startNext(uint32_t now,bool usb,bool safe){observe(now,usb,safe);if(!due(now)||!safe||round_>=Rounds)return false;++round_;phaseAt_=now;p_=Phase::Sample;return true;}
 bool terminal(uint32_t now,bool verified){if(p_!=Phase::Sample)return false;if(!verified||now-phaseAt_>=OpticalDeadline){stop(verified?Fault::SampleTimeout:Fault::Capture);return false;}p_=Phase::Write;phaseAt_=now;return true;}
 bool written(uint32_t now,bool ok){if(p_!=Phase::Write)return false;if(!ok||now-phaseAt_>=WriteDeadline){stop(ok?Fault::WriteTimeout:Fault::WriteFailed);return false;}++saved_;p_=round_==Rounds?Phase::Done:Phase::Rest;phaseAt_=now;return true;}
};
}}
