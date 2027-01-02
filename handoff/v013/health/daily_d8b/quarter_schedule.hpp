#pragma once
// Pure scheduling primitives for an opt-in D8b daily candidate. Wall clock UTC
// quarters coincide with Beijing local quarters. No clock writes, timers,
// hardware, or retained state side effects in this header.
#include <cstdint>
namespace lab { namespace d8b {
constexpr uint32_t Period=900, Lead=18, LateStart=2, Expiry=1800;
inline bool clockValid(uint64_t t){return t>=1700000000ull&&t<4102444800ull;}
inline uint64_t nextQuarter(uint64_t now){return clockValid(now)?(now/Period+1)*Period:0;}
inline uint64_t nextCandidate(uint64_t now){
 const auto q=nextQuarter(now);if(!q)return 0;
 return now>q-Lead+LateStart?q+Period:q;
}
inline uint64_t prewake(uint64_t now,uint64_t quarter){
 if(!clockValid(now)||!clockValid(quarter)||quarter%Period||quarter<=now||quarter-now>60||now>=quarter-Lead)return 0;
 return quarter-Lead;
}
struct Schedule {
 uint64_t last=0,quarter=0,inFlight=0,publishAt=0,visibleAt=0;
 uint16_t pending=0,visible=0;
 bool enabled=false;
 void disable(){*this=Schedule{};}
 bool enable(uint64_t now,bool verified){if(!verified||!clockValid(now))return false;disable();enabled=true;last=now;quarter=nextCandidate(now);return true;}
 bool observe(uint64_t now){
  if(!enabled)return false;
  if(!clockValid(now)||now<last){disable();return false;}
  last=now;
  if(publishAt&&now>=publishAt){visibleAt=publishAt;visible=pending;pending=0;publishAt=0;}
  if(visibleAt&&now-visibleAt>=Expiry){visibleAt=0;visible=0;}
  if(inFlight&&now>=inFlight){inFlight=0;} // late result must not publish
  if(quarter&&now>quarter-Lead+LateStart)quarter=nextCandidate(now);
  return true;
 }
 bool claim(uint64_t now,bool allowed){
  if(!observe(now)||!quarter||inFlight||now<quarter-Lead||now>quarter-Lead+LateStart)return false;
  const auto q=quarter;quarter+=Period; // consume even on failure
  if(!allowed)return false;
  inFlight=q;return true;
 }
 bool complete(uint64_t now,uint16_t bpm,bool verified){
  if(!observe(now)||!inFlight)return false;
  const auto target=inFlight;inFlight=0;
  if(!verified||bpm<35||bpm>185||bpm%5||now>=target)return false;
  pending=bpm;publishAt=target;return true;
 }
 bool holdsAwake(uint64_t now)const{return enabled&&(inFlight|| (publishAt&&now<publishAt));}
 uint64_t earlyWake(uint64_t now)const{return enabled?prewake(now,quarter):0;}
};
}}
