#pragma once
#include "battery_log.hpp"
namespace lab { namespace batfull {
#ifndef WATCHY_BAT_FULL_VERIFIED
#define WATCHY_BAT_FULL_VERIFIED 0
#endif
#ifndef WATCHY_BAT_FULL_STOP_MV
#define WATCHY_BAT_FULL_STOP_MV 0
#endif
#ifndef WATCHY_BAT_FULL_START_MV
#define WATCHY_BAT_FULL_START_MV 0
#endif
// Bounds are validation of explicit measured parameters, NEVER default limits.
inline bool ready(){return WATCHY_BAT_FULL_VERIFIED==1&&WATCHY_BAT_FULL_STOP_MV>=3000&&WATCHY_BAT_FULL_START_MV<=4450&&WATCHY_BAT_FULL_START_MV-WATCHY_BAT_FULL_STOP_MV>=250;}
inline bool trustworthy(const batlog::Sample&s){constexpr unsigned mask=batlog::MvValid|batlog::RawValid|batlog::ChargeKnown|batlog::Calibrated;return (s.flags&mask)==mask&&!(s.flags&(batlog::RailSuspect|batlog::Charging|batlog::UsbBlocked))&&s.cellMv;}
enum class Result:uint8_t {Continue,Complete,Fault};
inline Result decide(const batlog::Sample&s,bool first,unsigned start,unsigned stop){if(!trustworthy(s)||start<=stop)return Result::Fault;if(first)return s.cellMv>=start?Result::Continue:Result::Fault;return s.cellMv<=stop?Result::Complete:Result::Continue;}
struct Session {uint32_t epoch,last,check;};
inline uint32_t seal(const Session&s){return 0x46554c4cu^s.epoch^s.last;}
inline bool valid(const Session&s){return s.epoch>=1700000000u&&s.last>=s.epoch&&s.check==seal(s);}
}}
