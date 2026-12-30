#pragma once
#include <stdint.h>
namespace lab { namespace power {
// Observed owner states, not GPIO rail states or measured battery current.
// Categories overlap; never add them to infer energy. No new timer/task wake.
enum Flag:uint16_t {Usb=1u<<0,Panel=1u<<1,BleOwner=1u<<2,BleReady=1u<<3,WifiOwner=1u<<4,StepActive=1u<<5,PpgActive=1u<<6,SensorOwner=1u<<7,Weather=1u<<8,Maintenance=1u<<9};
constexpr unsigned Flags=10;
constexpr uint32_t Magic=0x50575231u;
struct Totals {uint64_t awake,deepWindow,idle,byFlag[Flags];uint32_t deepWakes;};
struct Journal {Totals totals;uint32_t magic,sequence,checksum,complement;};
inline uint32_t hash32(uint32_t h,uint32_t v){for(unsigned i=0;i<4;i++){h^=uint8_t(v>>(8*i));h*=16777619u;}return h;}
inline uint32_t hash64(uint32_t h,uint64_t v){h=hash32(h,uint32_t(v));return hash32(h,uint32_t(v>>32));}
inline uint32_t check(const Journal& j){
 uint32_t h=hash32(hash32(2166136261u,Magic),j.sequence);const auto&t=j.totals;
 h=hash64(h,t.awake);h=hash64(h,t.deepWindow);h=hash64(h,t.idle);for(auto n:t.byFlag)h=hash64(h,n);return hash32(h,t.deepWakes);
}
inline bool valid(const Journal& j,bool trusted,uint32_t sequence){
 if(!trusted||!sequence||j.magic!=Magic||j.sequence!=sequence||j.checksum!=check(j)||j.complement!=~j.checksum||j.totals.idle>j.totals.awake)return false;
 for(auto n:j.totals.byFlag)if(n>j.totals.awake)return false;
 return true;
}
inline uint64_t plus(uint64_t a,uint64_t b){return UINT64_MAX-a<b?UINT64_MAX:a+b;}
class Ledger {
 Totals totals_{};uint32_t when_=0;uint16_t mask_=0;bool started_=false;
 void close(uint32_t now){const uint32_t dt=now-when_;when_=now;totals_.awake=plus(totals_.awake,dt);if(!mask_)totals_.idle=plus(totals_.idle,dt);
  for(unsigned b=0;b<Flags;b++)if(mask_&(1u<<b))totals_.byFlag[b]=plus(totals_.byFlag[b],dt);
 }
 public:
 bool begin(uint32_t now,uint16_t mask,const Journal& j,bool trusted,uint32_t sequence,uint64_t deepWindowMs){
  totals_=Totals{};const bool accepted=valid(j,trusted,sequence);
  if(accepted){totals_=j.totals;totals_.deepWindow=plus(totals_.deepWindow,deepWindowMs);if(totals_.deepWakes<UINT32_MAX)++totals_.deepWakes;}
  when_=now;mask_=mask&((1u<<Flags)-1);started_=true;return accepted;
 }
 void observe(uint32_t now,uint16_t mask){mask&=(1u<<Flags)-1;if(!started_){when_=now;mask_=mask;started_=true;return;}
  // Close only on transitions or once per existing second of awake-loop work.
  // Unsigned elapsed intentionally handles millis rollover without a new wake.
  if(mask_!=mask||uint32_t(now-when_)>=1000){close(now);mask_=mask;}
 }
 Totals status(uint32_t now){if(started_)close(now);return totals_;}
 void reset(uint32_t now,uint16_t mask){totals_=Totals{};when_=now;mask_=mask&((1u<<Flags)-1);started_=true;}
 Journal checkpoint(uint32_t now,uint32_t sequence){if(started_)close(now);Journal j{};j.totals=totals_;j.magic=Magic;j.sequence=sequence;j.checksum=check(j);j.complement=~j.checksum;return j;}
};
}}
