#pragma once
#include "battery_log.hpp"
#include <stdint.h>
#ifndef WATCHY_BAT_CPU_VOLTAGE_VERIFIED
#define WATCHY_BAT_CPU_VOLTAGE_VERIFIED 0
#endif
#ifndef WATCHY_BAT_CPU_PLATFORM_VERIFIED
#define WATCHY_BAT_CPU_PLATFORM_VERIFIED 0
#endif
namespace lab { namespace batcpu {
// Proposed SOFTWARE early stop, not a proven protection threshold.
// Gates require measured calibration spanning the test and independent
// board safety validation. Never enable these solely from the cell label.
constexpr unsigned StopMv=3400,StartMv=3650;
constexpr uint32_t ArmWaitMs=120000,SampleMs=5000,MaxGapMs=12000,ScreenMs=60000;
inline constexpr bool gates(){return WATCHY_BAT_CPU_VOLTAGE_VERIFIED==1&&WATCHY_BAT_CPU_PLATFORM_VERIFIED==1;}
inline bool trustworthy(const batlog::Sample&s){
 constexpr unsigned mask=batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated;
 return (s.flags&mask)==mask&&!(s.flags&(batlog::RailSuspect|batlog::Charging|batlog::UsbBlocked))&&s.cellMv;
}
enum class Phase:uint8_t {Idle,Armed,Running,Stopped};
enum class Why:uint8_t {None,User,Usb,Limit,Guard,Clock,Read,Low,StartLow};
inline const char* reason(Why w){switch(w){case Why::User:return "MANUAL";case Why::Usb:return "USB";case Why::Limit:return "TIME LIMIT";case Why::Guard:return "GUARD";case Why::Clock:return "CLOCK";case Why::Read:return "BAD SAMPLE";case Why::Low:return "LOW VOLTAGE";case Why::StartLow:return "START LOW";default:return "NONE";}}
struct Control {
 Phase phase=Phase::Idle;Why why=Why::None;
 uint32_t armedMs=0,armedWall=0,maxMs=0,lastSampleMs=0,lastLogWall=0;
 bool offline=false,terminal=false,hasSample=false;
 batlog::Sample sample{};
 bool active()const{return phase==Phase::Armed||phase==Phase::Running;}
 bool running()const{return phase==Phase::Running;}
 bool shown()const{return phase!=Phase::Idle;}
 uint32_t remain(uint32_t now)const{const auto e=uint32_t(now-armedMs);return active()&&e<maxMs?(maxMs-e+999)/1000:0;}
 bool arm(uint32_t now,uint64_t wall,unsigned minutes,bool ready){
   if(active()||!ready||!gates()||!battery::validEpoch(wall)||(minutes!=5&&minutes!=15))return false;
   *this={};phase=Phase::Armed;armedMs=now;armedWall=uint32_t(wall);maxMs=minutes*60000u;return true;
 }
 bool stop(Why v,bool shutdown=false){if(!active())return false;phase=Phase::Stopped;why=v;terminal=shutdown;return true;}
 bool clockOK(uint32_t now,uint64_t wall)const{if(!battery::validEpoch(wall)||wall<armedWall)return false;
   const uint64_t d=wall-armedWall,e=uint32_t(now-armedMs)/1000u;return d>e?d-e<=5:e-d<=5;}
 // Power is always removed from the workload immediately on any stop.
 // Never rely on the display/RTC log/USB output completing to stop the load.
 bool service(uint32_t now,uint64_t wall,bool host,bool clear,bool guard){
   if(!active())return false;
   if(!host)offline=true;else if(offline)return stop(Why::Usb);
   if(!clockOK(now,wall))return stop(Why::Clock,running());
   if(uint32_t(now-armedMs)>=maxMs)return stop(Why::Limit);
   if(!guard)return stop(Why::Guard,running());
   if(phase==Phase::Armed&&uint32_t(now-armedMs)>=ArmWaitMs)return stop(Why::Limit);
   if(running()&&!clear)return stop(Why::Usb);
   if(running()&&uint32_t(now-lastSampleMs)>=MaxGapMs)return stop(Why::Read,true);
   return false;
 }
 bool due(uint32_t now,bool clear,bool idle)const{return active()&&offline&&clear&&idle&&(!hasSample||uint32_t(now-lastSampleMs)>=SampleMs);}
 // A rail/unknown value is diagnostic evidence, not a valid voltage.
 void accept(const batlog::Sample&s,uint32_t now){
   if(!active())return;
   const bool wasRunning=running();sample=s;hasSample=true;lastSampleMs=now;
   if(!trustworthy(s)){stop(Why::Read,wasRunning);return;}
   if(s.cellMv<=StopMv){stop(Why::Low,true);return;}
   if(!wasRunning&&s.cellMv<StartMv){stop(Why::StartLow);return;}
   phase=Phase::Running;
 }
 bool logDue(uint64_t epoch)const{return hasSample&&(!lastLogWall||epoch>=uint64_t(lastLogWall)+60);}
 bool burn(uint32_t now,bool guard,bool clear,bool busy)const{return gates()&&running()&&guard&&clear&&!busy&&uint32_t(now-lastSampleMs)<MaxGapMs&&remain(now)>0;}
};
inline batlog::End logReason(Why w){switch(w){case Why::User:return batlog::End::User;case Why::Usb:return batlog::End::Usb;case Why::Limit:return batlog::End::Limit;case Why::Guard:return batlog::End::Load;case Why::Clock:return batlog::End::Time;case Why::Low:return batlog::End::CalibratedLow;default:return batlog::End::ReadAbort;}}
}}
