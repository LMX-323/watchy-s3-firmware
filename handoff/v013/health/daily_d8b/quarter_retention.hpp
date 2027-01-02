#pragma once
// Opt-in quarter scheduler candidate with retained raw ratio; hardware owner
// must supply trusted deep-wake proof and verified sensor shutdown.
// Never persist an unfinished measurement or a pending publication.
#include "quarter_schedule.hpp"
#include <cstdint>
namespace lab { namespace d8b {
constexpr uint32_t QuarterMagic=0x44384231u;
struct QuarterJournal{
 uint32_t magic=0,last=0,quarter=0,visibleAt=0;
 uint16_t bpm=0,ratio=0;
 uint32_t checksum=0;
};
inline uint32_t quarterCrc(const QuarterJournal&j){
 uint32_t h=2166136261u;
 const uint32_t w[]={j.magic,j.last,j.quarter,j.visibleAt,j.bpm,j.ratio};
 for(auto v:w)for(int b=0;b<4;b++){h^=uint8_t(v>>(b*8));h*=16777619u;}
 return h;
}
struct QuarterSample{bool valid=false;uint16_t bpm=0,ratio=0;uint32_t epoch=0;};
inline bool ratioValid(uint16_t r){return r==0||(r>=100&&r<=5000);}
class RetainedQuarter{
 Schedule s_{};
 uint16_t pendingRatio_=0,visibleRatio_=0;
 void clearRatios(){pendingRatio_=visibleRatio_=0;}
public:
 bool enable(uint64_t now,bool verified){if(!s_.enable(now,verified))return false;clearRatios();return true;}
 void disable(){s_.disable();clearRatios();}
 bool enabled()const{return s_.enabled;}
 bool observe(uint64_t now){
  const auto old=s_.publishAt;
  if(!s_.observe(now)){clearRatios();return false;}
  if(old&&!s_.publishAt){visibleRatio_=pendingRatio_;pendingRatio_=0;}
  if(!s_.visibleAt)visibleRatio_=0;
  return true;
 }
 bool claim(uint64_t now,bool allowed){return observe(now)&&s_.claim(now,allowed);}
 bool complete(uint64_t now,uint16_t bpm,uint16_t rawRatio,bool sourceProof,bool stopped){
  if(!observe(now))return false;
  // The HR and independently proven ratio are optional from same window;
  // malformed or absent optical proof yields HR-only, never stale R.
  if(!stopped)return s_.complete(now,0,false);
  if(!s_.complete(now,bpm,true))return false;
  pendingRatio_=sourceProof&&ratioValid(rawRatio)?rawRatio:0;
  return true;
 }
 bool holdsAwake(uint64_t now)const{return s_.holdsAwake(now);}
 uint64_t earlyWake(uint64_t now)const{return s_.earlyWake(now);}
 QuarterSample latest(uint64_t now)const{
  if(!s_.enabled||!clockValid(now)||now<s_.last||!s_.visibleAt||now<s_.visibleAt||now-s_.visibleAt>=Expiry)return {};
  QuarterSample r;r.valid=true;r.bpm=s_.visible;r.ratio=visibleRatio_;r.epoch=uint32_t(s_.visibleAt);return r;
 }
 QuarterJournal journal() const {
  QuarterJournal j;
  if(!s_.enabled||s_.inFlight||s_.publishAt||!clockValid(s_.last))return j;
  j.magic=QuarterMagic;j.last=uint32_t(s_.last);j.quarter=uint32_t(s_.quarter);j.visibleAt=uint32_t(s_.visibleAt);
  j.bpm=s_.visible;j.ratio=visibleRatio_;j.checksum=quarterCrc(j);return j;
 }
 bool restore(const QuarterJournal&j,bool trusted,uint64_t now){
  disable();
  if(!trusted||!clockValid(now)||j.magic!=QuarterMagic||quarterCrc(j)!=j.checksum||
     !clockValid(j.last)||now<j.last||!clockValid(j.quarter)||j.quarter%Period||
     j.quarter<=j.last||j.quarter>j.last+Period+Lead)return false;
  if(j.visibleAt){
   if(!clockValid(j.visibleAt)||j.visibleAt%Period||j.visibleAt>j.last||j.bpm<35||j.bpm>185||j.bpm%5||!ratioValid(j.ratio))return false;
  }else if(j.bpm||j.ratio)return false;
  s_.enabled=true;s_.last=j.last;s_.quarter=j.quarter;s_.visible=j.bpm;s_.visibleAt=j.visibleAt;visibleRatio_=j.ratio;
  return observe(now);
 }
};
}}
