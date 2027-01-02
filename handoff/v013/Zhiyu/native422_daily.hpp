#pragma once
// Requires a separately supplied, hash-pinned Bosch BMA422 feature stream.
// No external wake GPIO, TF/NVS, feature reset at midnight, or software count.
// Included after BasicStepRuntime. Sensor ownership is synchronous UI-loop only.
#include "native422_blob_local.hpp"
#include <cstring>
#include <algorithm>
#include <cstdint>
namespace lab {
namespace native422 {
constexpr uint32_t Magic=0x422da112u, MaxCount=999999u;
constexpr uint16_t ConfigId=0x04cd, FeatureBase=0x100;
constexpr uint8_t Addr=0x19, Chip=0x12, Conf=0xa8,Range=0;
enum Flag:uint32_t{Enabled=1,Active=2,Known=4,Partial=8,Original=16};
struct Journal {uint32_t magic,flags,original,raw,count,stamp,powerStamp,check;};
inline uint32_t crc(const Journal&j){
 uint32_t c=0xffffffffu;const uint32_t words[]={j.flags,j.original,j.raw,j.count,j.stamp,j.powerStamp};
 for(uint32_t v:words)for(unsigned i=0;i<4;i++){c^=uint8_t(v>>(i*8));for(unsigned n=0;n<8;n++)c=(c>>1)^((c&1)?0xedb88320u:0u);}
 return ~c;
}
inline bool valid(const Journal&j){
 return j.magic==Magic&&!(j.flags&~31u)&&j.count<=MaxCount&&j.check==crc(j)&&
  (!(j.flags&Active)||((j.flags&(Original|Enabled))==(Original|Enabled)))&&
  (!(j.flags&Original)||((j.original>>8)&255u)==0u)&&
  (!(j.flags&Known)||stepDay(j.stamp))&&(!j.powerStamp||stepDay(j.powerStamp));
}
inline void save(Journal&to,Journal j){j.magic=Magic;j.check=crc(j);to.magic=0;
 to.flags=j.flags;to.original=j.original;to.raw=j.raw;to.count=j.count;to.stamp=j.stamp;to.powerStamp=j.powerStamp;to.check=j.check;j.magic=Magic;to.magic=Magic;}
inline bool deltaFor(uint32_t old,uint32_t now,uint32_t elapsed,uint32_t&d){
 // 5 steps/s is already a generous test envelope; never turn a sensor reset
 // into a large positive count. A true wrap must cross UINT32_MAX nearby.
 if(now<old&&!(old>=0xffff0000u&&now<=0x0000ffffu))return false;
 d=now-old;return uint64_t(d)<=uint64_t(elapsed)*5u+16u;
}
inline void baseline(Journal&j,uint32_t raw,uint64_t epoch,bool continuous){
 const auto oldDay=stepDay(j.stamp),newDay=stepDay(epoch);
 const bool known=(j.flags&Known)!=0;
 if(!newDay){j.flags&=~Known;j.flags|=Partial;return;}
 const uint32_t now=uint32_t(epoch);
 if(!known||!oldDay||oldDay!=newDay){
  // A gap spanning local midnight cannot be split from a cumulative
  // hardware register. Rebase and omit the ambiguous inter-day interval.
  const bool onBoundary=known&&oldDay+1==newDay&&now>=j.stamp&&now-j.stamp<=90&&continuous&&((now+8u*3600u)%86400u)<=3;
  j.count=0;j.flags|=Known;
  if(onBoundary)j.flags&=~Partial;else j.flags|=Partial;
 }else if(!continuous||now<j.stamp||now-j.stamp>24u*3600u){j.flags|=Partial;}
 else if(now!=j.stamp){uint32_t d=0;if(deltaFor(j.raw,raw,now-j.stamp,d)&&d<=MaxCount-j.count)j.count+=d;else j.flags|=Partial;}
 j.raw=raw;j.stamp=now;
}
}
// Public code implements the validated register protocol; the proprietary
// bytes are generated only into an explicitly staged build by stage_native422.
template<class Bus> class NativeDailyStepRuntime {
 Bus& bus_;StepPowerJournal* power_;BasicStepRuntime<Bus> rawMotion_;native422::Journal* retained_=nullptr;
 native422::Journal j_{};bool initialized_=false,unsafe_=false,failed_=false,motion_=false,borrow_=false,allowStart_=false,forceStop_=false,clockBroken_=false;
 uint64_t lastMinute_=UINT64_MAX;uint32_t lastMotionTry_=0,lastMotionAt_=0;int16_t x_=0,y_=0,z_=0;bool sample_=false;
 uint8_t phase_=0,error_=0;
 bool r(uint8_t reg,uint8_t&v){return bus_.read(native422::Addr,reg,&v,1);}
 bool w(uint8_t reg,uint8_t v){return bus_.write(native422::Addr,reg,v);}
 bool eq(uint8_t a,uint8_t b){uint8_t v=0;return r(a,v)&&v==b;}
 bool put(uint8_t a,uint8_t b){if(!w(a,b))return false;delay(2);return eq(a,b);}
 bool who(){return bus_.begin()&&eq(0,native422::Chip)&&eq(0,native422::Chip);}
 bool status(){return eq(0x2a,1)&&r(2,error_)&&!(error_&0x1f);}
 bool active()const{return (j_.flags&native422::Active)!=0;}
 void save(){if(retained_)native422::save(*retained_,j_);}
 bool pointer(uint16_t half){return half<=0xfffu&&w(0x5b,uint8_t(half&15))&&w(0x5c,uint8_t(half>>4));}
 bool feature(uint8_t*f,bool write=false){
  for(unsigned off=0;off<38;off+=16){const auto n=std::min(16u,38u-off);
   if(!pointer(native422::FeatureBase+off/2))return false;
   if(write?!bus_.write(native422::Addr,0x5e,f+off,n):!bus_.read(native422::Addr,0x5e,f+off,n))return false;
  }return pointer(native422::FeatureBase);
 }
 bool correctFeature(bool needEnable){
  uint8_t a[38]{},b[38]{};
  return feature(a)&&feature(b)&&!memcmp(a,b,38)&&uint16_t(a[0x22]|(uint16_t(a[0x23])<<8))==native422::ConfigId&&(!needEnable||(a[0xb]&0x10));
 }
 bool regCounter(uint32_t&v){uint8_t b[4]{};
  if(!status()||!bus_.read(native422::Addr,0x1e,b,4))return false;
  v=uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);return true;
 }
 bool counter(uint32_t&v){uint32_t a=0,b=0;if(!regCounter(a)||!regCounter(b))return false;uint32_t d=b-a;if(d>8)return false;v=b;return true;}
 bool controls(){uint8_t range=0,p=0;return who()&&status()&&eq(0x7d,4)&&eq(0x40,native422::Conf)&&r(0x41,range)&&(range&3)==0&&r(0x7c,p)&&!(p&1);}
 bool retainedSensor(){return controls()&&correctFeature(true);}
 bool rollback(){
  if(!(j_.flags&native422::Original)){unsafe_=true;return false;}
  const uint32_t o=j_.original;const uint8_t p=uint8_t(o),pc=uint8_t(o>>8),ac=uint8_t(o>>16),range=uint8_t(o>>24);
  bool ok=who()&&w(0x7e,0xb6);if(ok)delay(10);
  ok=ok&&who()&&eq(0x2a,0)&&put(0x7c,uint8_t(p&~1))&&put(0x7d,0)&&put(0x40,ac)&&put(0x41,range)&&put(0x7d,pc)&&put(0x7c,p)&&eq(0x2a,0);
  if(ok){j_.flags&=~(native422::Active|native422::Original);j_.flags|=native422::Partial;save();}
  unsafe_=!ok;return ok;
 }
 bool fail(uint8_t phase){phase_=phase;failed_=true;j_.flags|=native422::Partial;if(j_.flags&native422::Original)rollback();else save();return false;}
 bool startNative(uint64_t epoch){
  using namespace native422;
  if(active()||unsafe_||motion_||!allowStart_||!stepDay(epoch))return false;
  uint8_t p=0,pc=0,ac=0,range=0,in=0,lo=0,hi=0;
  phase_=1;failed_=false;
  if(!who()||!r(0x2a,in)||in!=0||!r(2,error_)||(error_&0x1f)||!r(0x7c,p)||!r(0x7d,pc)||pc!=0||!r(0x40,ac)||!r(0x41,range)){failed_=true;return false;}
  // Persist the exact ordinary register state before the first destructive
  // sensor operation; only a verified same-family sensor can be modified.
  j_.original=uint32_t(p)|(uint32_t(pc)<<8)|(uint32_t(ac)<<16)|(uint32_t(range)<<24);
  j_.flags|=Original;save();
  if(!put(0x7c,uint8_t(p&~1))||!w(0x59,0))return fail(2);
  static_assert(sizeof(native422blob::Config)==6144,"BMA422 stream size mismatch");
  for(unsigned off=0;off<sizeof(native422blob::Config);off+=16)
   if(!pointer(off/2)||!bus_.write(Addr,0x5e,native422blob::Config+off,16))return fail(3);
  if(!w(0x59,1))return fail(4);
  delay(200);
  if(!status()||!r(0x5b,lo)||!r(0x5c,hi)||uint16_t((lo&15)|(uint16_t(hi)<<4))!=FeatureBase||!correctFeature(false))return fail(5);
  uint8_t f[38]{},b[38]{};if(!feature(f))return fail(6);
  f[0xb]|=0x10;
  if(!feature(f,true)||!feature(b)||memcmp(f,b,38))return fail(7);
  if(!put(0x40,Conf)||!put(0x41,uint8_t(range&~3u))||!put(0x7d,4))return fail(8);
  delay(20);
  if(!retainedSensor())return fail(9);
  uint32_t raw=0;if(!counter(raw))return fail(10);
  j_.flags|=Active;baseline(j_,raw,epoch,false);save();phase_=11;initialized_=true;return true;
 }
 bool readMinute(uint64_t epoch){
  if(!active()||unsafe_)return false;
  uint32_t raw=0;
  // Full verification happens at each reboot (normally the minute deep
  // wake). During a continuous awake interval check controls with count;
  // avoid unnecessary 38-byte RAM transactions every second.
  if(!controls()||!counter(raw))return fail(14);
  native422::baseline(j_,raw,epoch,!clockBroken_);clockBroken_=false;save();return true;
 }
 static int16_t decode(uint8_t lo,uint8_t hi){
  // Native +/-2g has signed left-aligned 12-bit data: 16384 counts/g.
  const uint16_t v=uint16_t(lo)|(uint16_t(hi)<<8);const int32_t s=(v&0x8000)?int32_t(v)-65536:int32_t(v);
  return int16_t(s*1000/16384);
 }
 bool readBorrow(uint32_t now){
  if(uint32_t(now-lastMotionTry_)<8)return sample_;
  if(sample_&&uint32_t(now-lastMotionAt_)<18)return true;
  lastMotionTry_=now;uint8_t rdy=0,b[6]{};
  if(!r(0x03,rdy)){sample_=false;return false;}
  if(!(rdy&0x80))return sample_;
  if(!bus_.read(native422::Addr,0x12,b,6)){sample_=false;return false;}
  x_=decode(b[0],b[1]);y_=decode(b[2],b[3]);z_=decode(b[4],b[5]);
  const int32_t m=int32_t(x_)*x_+int32_t(y_)*y_+int32_t(z_)*z_;
  sample_=m>=90000&&m<=12250000&&abs(x_)<1990&&abs(y_)<1990&&abs(z_)<1990;
  if(sample_)lastMotionAt_=now;
  return sample_;
 }
 public:
 explicit NativeDailyStepRuntime(Bus&b,StepPowerJournal*power=nullptr):bus_(b),power_(power),rawMotion_(b,power){}
 void bindNativeJournal(native422::Journal&j){retained_=&j;}
 bool nativeEnabled()const{return (j_.flags&native422::Enabled)!=0;}
 bool nativeActive()const{return active();}
 unsigned nativePhase()const{return phase_;}
 void setNativePower(bool allow,bool stop,uint64_t epoch){
  allowStart_=allow;forceStop_=stop;
  if(allow&&stepDay(epoch)){j_.powerStamp=uint32_t(epoch);}
  // Unknown transient cache at every timer wake is not a reason to disable
  // a validated hardware counter. A known low reading stops immediately,
  // and absent battery evidence is bounded to five minutes.
  if(active()&&!allow&&stepDay(epoch)&&(!j_.powerStamp||epoch<j_.powerStamp||epoch-j_.powerStamp>300))forceStop_=true;
 }
 bool configureNative(bool on,uint64_t epoch){
  if(unsafe_||motion_)return false;
  if(!on){if(active()&&!rollback())return false;j_.flags&=~native422::Enabled;save();return true;}
  j_.flags|=native422::Enabled;failed_=false;lastMinute_=UINT64_MAX;
  // Re-enabling is a logical preference; actual init waits for verified power.
  save();(void)epoch;return true;
 }
 bool recoverPower(bool trusted){
  using namespace native422;
  initialized_=true;
  bool okLegacy=rawMotion_.recoverPower(trusted);if(!okLegacy){unsafe_=true;return false;}
  if(retained_&&valid(*retained_)){
   j_=*retained_;
   if(j_.flags&Original){
    if(trusted&&active()&&retainedSensor()){phase_=11;return true;}
    // Sensor was reset, config changed or a write was interrupted.
    // Preserve only this day's already observed count; rebase next start.
    if(!rollback())return false;
   }
   if(!trusted){j_.flags&=~Known;j_.flags|=Partial;}
   save();return true;
  }
  j_={};j_.flags=Enabled|Partial;
  // Invalid retention cannot authorize arbitrary register restore. Avoid
  // claiming ownership of another initialized BMA feature image.
  uint8_t in=0;
  if(who()&&r(0x2a,in)&&in!=0){
   if(in==1&&correctFeature(true)&&w(0x7e,0xb6)){delay(10);if(!eq(0x2a,0)||!eq(0x7d,0))unsafe_=true;}
   else unsafe_=true;
  }
  save();return !unsafe_;
 }
 void restore(const StepJournal&,bool trusted,uint64_t epoch){
  if(!initialized_)recoverPower(trusted);
  if(!trusted||!stepDay(epoch)){clockBroken_=true;if(active()&&!trusted)rollback();j_.flags|=native422::Partial;save();}
 }
 void tick(uint64_t epoch,uint32_t){
  if(unsafe_)return;
  if(!stepDay(epoch)){clockBroken_=true;if(active()&&!motion_)rollback();return;}
  if((forceStop_||!nativeEnabled())&&active()&&!motion_){(void)readMinute(epoch);if(active())rollback();return;}
  if(!nativeEnabled()||forceStop_)return;
  if(!active()){
   if(!allowStart_||motion_||failed_)return;
   if(epoch/60u==lastMinute_)return;
   lastMinute_=epoch/60u;(void)startNative(epoch);return;
  }
  const uint64_t minute=epoch/60u;if(minute!=lastMinute_){lastMinute_=minute;(void)readMinute(epoch);}
 }
 bool motionStart(){
  if(unsafe_)return false;
  if(motion_)return true;
  if(active()){if(!controls())return false;borrow_=true;sample_=false;lastMotionTry_=millis()-8;motion_=true;return true;}
  borrow_=false;motion_=rawMotion_.motionStart();return motion_;
 }
 bool motionStop(){if(!motion_)return !unsafe_;motion_=false;sample_=false;
  if(borrow_){borrow_=false;return !unsafe_;}
  const bool ok=rawMotion_.motionStop();if(!ok)unsafe_=true;return ok;
 }
 bool motionRead(int16_t&x,int16_t&y,int16_t&z,uint32_t&at){
  if(!motion_||unsafe_)return false;
  if(!borrow_)return rawMotion_.motionRead(x,y,z,at);
  const uint32_t now=millis();if(!readBorrow(now)||uint32_t(now-lastMotionAt_)>60)return false;
  x=x_;y=y_;z=z_;at=lastMotionAt_;return true;
 }
 bool motionRead(int16_t&x,int16_t&y,int16_t&z){uint32_t at=0;return motionRead(x,y,z,at);}
 // Legacy experiment API kept solely for immutable stage/health callers; no
 // software step detector can be started or double count in the native build.
 bool start(uint64_t epoch,uint32_t=60000,bool=false){return configureNative(true,epoch);}
 bool stop(){return configureNative(false,j_.stamp);}
 bool running()const{return false;} bool backgroundRunning()const{return false;}bool manualVerified()const{return active();}bool failed()const{return failed_;}bool unsafe()const{return unsafe_||rawMotion_.unsafe();}
 bool awakeRequired()const{return motion_||unsafe();}
 bool preSleep(){return !motion_&&!unsafe();}
 bool probe(){return who();}
 uint8_t addr()const{return native422::Addr;}
 bmahwd::Snapshot hardwareProbe(){return bmahwd::inspect(bus_,!motion_&&!unsafe());}
 StepDiagnostics diagnostics()const{return {};}
 bool known()const{return (j_.flags&native422::Known)&&nativeEnabled()&&!unsafe_&&!failed_;}
 uint32_t count()const{return j_.count;}
 StepJournal journal(uint64_t epoch)const{StepJournal j{StepJournalMagic,stepDay(epoch),count(),known()?uint32_t(epoch):0,0};j.checksum=stepChecksum(j);return j;}
 watchy::mite::StepsView view()const{
  using namespace watchy::mite;StepsView v{};v.stepsValid=v.stepsFresh=known();v.steps=count();
  v.stepRunning=false;v.stepToggleAllowed=!unsafe_;v.stopRequired=unsafe_;v.synthetic=false;
  v.partialOnly=(j_.flags&native422::Partial)!=0;v.backgroundFace=nativeEnabled();
  v.phase=unsafe_||failed_?StepsPhase::Fault:known()?StepsPhase::Result:StepsPhase::Off;return v;
 }
};
}
