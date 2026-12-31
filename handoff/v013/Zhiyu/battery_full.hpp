#pragma once
#include "battery_log.hpp"
#include "battery_persist.hpp"
namespace lab { namespace batfull {
#ifndef WATCHY_BAT_FULL_VERIFIED
#define WATCHY_BAT_FULL_VERIFIED 0
#endif
#ifndef WATCHY_BAT_FULL_PLATFORM_VERIFIED
#define WATCHY_BAT_FULL_PLATFORM_VERIFIED 0
#endif
// Explicit candidate only. The supplier's reported divider/charger design
// does not establish ADC scale, actual cutoff or safe margin on this board.
#ifndef WATCHY_BAT_FULL_CUTOFF_PRESET_3200
#define WATCHY_BAT_FULL_CUTOFF_PRESET_3200 0
#endif
#ifndef WATCHY_BAT_FULL_CUTOFF_PRESET_3400
#define WATCHY_BAT_FULL_CUTOFF_PRESET_3400 0
#endif
#if WATCHY_BAT_FULL_CUTOFF_PRESET_3200 && WATCHY_BAT_FULL_CUTOFF_PRESET_3400
#error conflicting battery cutoff presets
#endif
#if WATCHY_BAT_FULL_CUTOFF_PRESET_3400 == 1
#if defined(WATCHY_BAT_FULL_STOP_MV) && WATCHY_BAT_FULL_STOP_MV != 3400
#error 3400 mV preset conflicts with an explicitly different stop value
#endif
#ifndef WATCHY_BAT_FULL_STOP_MV
#define WATCHY_BAT_FULL_STOP_MV 3400
#endif
#elif WATCHY_BAT_FULL_CUTOFF_PRESET_3200 == 1
#if defined(WATCHY_BAT_FULL_STOP_MV) && WATCHY_BAT_FULL_STOP_MV != 3200
#error 3200 mV preset conflicts with an explicitly different stop value
#endif
#ifndef WATCHY_BAT_FULL_STOP_MV
#define WATCHY_BAT_FULL_STOP_MV 3200
#endif
#elif !defined(WATCHY_BAT_FULL_STOP_MV)
#define WATCHY_BAT_FULL_STOP_MV 0
#endif
#ifndef WATCHY_BAT_FULL_START_MV
#define WATCHY_BAT_FULL_START_MV 0
#endif
// Bounds are validation of explicit measured parameters, NEVER default limits.
inline bool ready(){return WATCHY_BAT_FULL_VERIFIED==1&&WATCHY_BAT_FULL_PLATFORM_VERIFIED==1&&WATCHY_BAT_FULL_STOP_MV>=3000&&WATCHY_BAT_FULL_START_MV<=4450&&WATCHY_BAT_FULL_START_MV-WATCHY_BAT_FULL_STOP_MV>=250;}
inline bool trustworthy(const batlog::Sample&s){constexpr unsigned mask=batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated;return (s.flags&mask)==mask&&!(s.flags&(batlog::RailSuspect|batlog::Charging|batlog::UsbBlocked))&&s.cellMv;}
enum class Result:uint8_t {Continue,Complete,Fault};
inline Result decide(const batlog::Sample&s,bool first,unsigned start,unsigned stop){if(!trustworthy(s)||start<=stop)return Result::Fault;if(first)return s.cellMv>=start?Result::Continue:Result::Fault;return s.cellMv<=stop?Result::Complete:Result::Continue;}
constexpr uint32_t SampleSec=300, SampleDeadline=420, ArmDeadline=900, TotalDeadline=7*86400, WakeBudget=60;
struct Session {uint32_t epoch,last,check,nonce,nonce2,rows,budget,lastBudget,wakeWall,seq;};
inline uint32_t seal(const Session&s){uint32_t h=0x46554c4cu;for(uint32_t v:{s.epoch,s.last,s.nonce,s.nonce2,s.rows,s.budget,s.lastBudget,s.wakeWall,s.seq})h=battery::mix(h,v);return h;}
inline bool valid(const Session&s){return s.epoch>=1700000000u&&s.last>=s.epoch&&s.check==seal(s)&&s.lastBudget<=TotalDeadline&&s.rows<2048;}
inline bool expired(const Session&s,uint32_t wall,uint32_t elapsed){if(!valid(s)||wall<s.last||wall<s.epoch||elapsed>TotalDeadline||s.budget>TotalDeadline-elapsed)return true;const uint32_t now=s.budget+elapsed;return wall-s.epoch>=TotalDeadline||now>=TotalDeadline||wall-s.last>=(s.rows?SampleDeadline:ArmDeadline)||(now>=s.lastBudget&&now-s.lastBudget>=(s.rows?SampleDeadline:ArmDeadline));}
inline bool recover(Session&s,bool trusted,uint32_t seq,uint32_t wall){if(!trusted||!valid(s)||!seq||seq!=s.seq||wall<s.wakeWall||wall-s.wakeWall>90||s.budget>TotalDeadline-WakeBudget)return false;s.budget+=WakeBudget;s.check=seal(s);return true;}
enum class TerminalAction:uint8_t {Wait,Render,SleepNoKeys,SleepWithKeys};
inline TerminalAction terminalAction(bool pending,uint32_t ioAge,uint32_t totalAge,bool panelFault,bool busy,bool submitted,bool ack){
 if(pending)return ioAge<2500?TerminalAction::Wait:TerminalAction::SleepNoKeys;
 if(panelFault||totalAge>=10000)return TerminalAction::SleepNoKeys;
 if(busy)return TerminalAction::Wait;
 if(!submitted)return TerminalAction::Render;
 return ack?TerminalAction::SleepWithKeys:TerminalAction::SleepNoKeys;
}
inline void metadata(uint8_t*p,const Session&s,unsigned start,unsigned stop){batpersist::put(p,s.epoch);batpersist::put(p+4,5);batpersist::put(p+8,start);batpersist::put(p+12,stop);batpersist::put(p+16,s.nonce);batpersist::put(p+20,s.nonce2);}
// Absolute wall time is checked against a separate awake monotonic timer.
inline bool clockOK(uint32_t wall,uint32_t anchor,uint32_t elapsed){if(wall<anchor)return false;const uint32_t d=wall-anchor;return d>elapsed?d-elapsed<=5:elapsed-d<=5;}
}}


