#pragma once
#include <cstdint>
#include <cstddef>
namespace lab{namespace ppgbg{
constexpr uint32_t Magic=0x50424731u;
struct Journal {uint32_t magic,flags,lastEpoch,nextEpoch,resultEpoch,bpm,ratio,checksum;};
struct Sample {uint16_t bpm=0,ratio=0;uint16_t ageMinutes=0;bool valid=false;};
inline bool validTime(uint64_t now){return now>=1700000000ull&&now<4102444800ull;}
inline bool intervalValid(uint8_t n){return n==0||n==5||n==10||n==15||n==30;}
inline uint32_t checksum(const Journal&j){
 uint32_t h=2166136261u;const uint32_t fields[]={j.flags,j.lastEpoch,j.nextEpoch,j.resultEpoch,j.bpm,j.ratio};
 for(auto v:fields)for(unsigned i=0;i<4;i++){h^=uint8_t(v>>(8*i));h*=16777619u;}
 return h;
}
// No NVS/clock/sleep calls. RTC retention is accepted only after verified deep wake.
// One due slot is consumed regardless of success, never catch up or auto retry.
class Schedule{
 Journal j_{};
 static bool sampleValid(uint32_t bpm,uint32_t ratio){return bpm>=35&&bpm<=200&&ratio>=100&&ratio<=5000;}
 uint32_t dueAfter(uint32_t now) const{return (now/60u+interval())*60u;}
 void wipeSample(){j_.resultEpoch=j_.bpm=j_.ratio=0;}
 void reset(){j_={};j_.magic=Magic;}
public:
 uint8_t interval()const{return uint8_t(j_.flags&0xffu);}
 bool verified()const{return (j_.flags&0x100u)!=0;}
 bool allowUnknownBattery()const{return (j_.flags&0x200u)!=0;}
 void restore(const Journal& other,bool trusted,uint64_t now){
  reset();if(!trusted||!validTime(now)||other.magic!=Magic||other.checksum!=checksum(other)||
    (other.flags&~0x3ffu)||!intervalValid(uint8_t(other.flags))||!validTime(other.lastEpoch)||other.lastEpoch>now)return;
  if((other.flags&255u)&&(!(other.flags&0x100u)||!validTime(other.nextEpoch)||other.nextEpoch%60u||other.nextEpoch>other.lastEpoch+1800u))return;
  if((other.flags&0x200u)&&((other.flags&255u)<15u||!(other.flags&0x100u)))return;
  if(!(other.flags&255u)&&(other.nextEpoch||other.resultEpoch||other.bpm||other.ratio))return;
  if(other.resultEpoch&&(!validTime(other.resultEpoch)||other.resultEpoch>now||other.resultEpoch>other.lastEpoch||!sampleValid(other.bpm,other.ratio)))return;
  if(!other.resultEpoch&&(other.bpm||other.ratio))return;
  j_=other;observeClock(now);
 }
 bool observeClock(uint64_t now){
  if(!validTime(now)||(j_.lastEpoch&&now<j_.lastEpoch)){reset();return false;}
  j_.lastEpoch=uint32_t(now);return true;
 }
 // A real manual result, not a user-supplied boolean or simulated sensor.
 bool verifyManual(uint64_t now,uint16_t bpm,uint16_t ratio,bool shutdownVerified){
  if(!shutdownVerified||!sampleValid(bpm,ratio)||!observeClock(now))return false;
  j_.flags|=0x100u;return true;
 }
 bool configure(uint8_t minutes,uint64_t now){
  if(!intervalValid(minutes))return false;
  if(!minutes){j_.flags&=0x100u;j_.nextEpoch=0;wipeSample();return true;}
  if(!verified()||!observeClock(now))return false;
  j_.flags=(j_.flags&(minutes>=15?0x300u:0x100u))|minutes;j_.nextEpoch=dueAfter(uint32_t(now));return true;
 }
 bool setAllowUnknownBattery(bool on){
  if(!on){j_.flags&=~0x200u;return true;}
  if(!verified()||interval()<15)return false;
  j_.flags|=0x200u;return true;
 }
 bool batteryAllowed(bool usb,bool known,uint8_t bars)const{
  return !usb&&(known?bars>0:allowUnknownBattery()&&interval()>=15);
 }
 bool due(uint64_t now)const{return interval()&&verified()&&validTime(now)&&now>=j_.lastEpoch&&j_.nextEpoch&&now>=j_.nextEpoch;}
 bool claim(uint64_t now){
  if(!due(now)||!observeClock(now))return false;
  j_.nextEpoch=dueAfter(uint32_t(now));return true;
 }
 bool accept(uint64_t now,uint16_t bpm,uint16_t ratio,bool shutdownVerified){
  if(!interval()||!verified()||!shutdownVerified||!sampleValid(bpm,ratio)||!observeClock(now))return false;
  j_.resultEpoch=uint32_t(now);j_.bpm=bpm;j_.ratio=ratio;return true;
 }
 Sample latest(uint64_t now)const{
  Sample s{};if(!verified()||!interval()||!validTime(now)||now<j_.lastEpoch||!j_.resultEpoch||now<j_.resultEpoch||
   now-j_.resultEpoch>=unsigned(interval())*120u||!sampleValid(j_.bpm,j_.ratio))return s;
  s.valid=true;s.bpm=uint16_t(j_.bpm);s.ratio=uint16_t(j_.ratio);s.ageMinutes=uint16_t((now-j_.resultEpoch)/60u);return s;
 }
 Journal journal()const{Journal r=j_;r.magic=Magic;r.checksum=checksum(r);return r;}
 bool expire(uint64_t now){
  if(!j_.resultEpoch)return false;
  if(latest(now).valid)return false;
  wipeSample();return true;
 }
};
inline uint8_t nextInterval(uint8_t current,bool forward){
 constexpr uint8_t opts[]={0,5,10,15,30};size_t i=0;while(i<4&&opts[i]!=current)++i;
 return opts[forward?(i+1)%5:(i+4)%5];
}
}}
