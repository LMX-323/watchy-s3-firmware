#pragma once
// Private, fixed-size, volatile/RTC-only history; no sensor, TF, NVS or radio IO.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <type_traits>
namespace lab { namespace healthhist {
constexpr unsigned Slots=96;
constexpr uint32_t Period=900,Magic=0x48323431u;
inline bool clockValid(uint64_t t){return t>=1700000000ull&&t<4102444800ull;}
inline bool hrValid(unsigned x){return x>=35&&x<=200;}
inline bool oxValid(unsigned x){return x>=70&&x<=100;}
struct Point{uint8_t hr,oxygen;};
struct View{Point points[Slots]{};bool clockKnown=false;};
struct Journal{
 uint32_t magic,lastEpoch,notBefore,lastResult;
 Point ring[Slots];
 uint32_t crc;
};
static_assert(sizeof(Point)==2&&sizeof(Journal)==212&&std::is_trivially_default_constructible<Journal>::value,"bounded uninitialized RTC layout");
inline uint32_t checksum(const Journal&j){
 uint32_t x=0xffffffffu;
 const auto* b=reinterpret_cast<const uint8_t*>(&j);
 for(size_t i=offsetof(Journal,lastEpoch);i<offsetof(Journal,crc);++i){
  x^=b[i];for(unsigned n=0;n<8;++n)x=(x>>1)^((0u-(x&1u))&0xedb88320u);
 }return ~x;
}
class History{
 Journal j_{};
 void reset(uint64_t now){j_={};if(clockValid(now)){j_.lastEpoch=j_.notBefore=uint32_t(now);}}
public:
 void invalidate(uint64_t now){reset(now);}
 void restore(const Journal& in,bool trusted,uint64_t now){
  reset(now);
  if(!trusted||!clockValid(now)||in.magic!=Magic||in.crc!=checksum(in)||
     !clockValid(in.lastEpoch)||!clockValid(in.notBefore)||in.notBefore>in.lastEpoch||
     in.lastEpoch>now||now-in.lastEpoch>=Slots*Period||
     (in.lastResult&&(!clockValid(in.lastResult)||in.lastResult<in.notBefore||in.lastResult>in.lastEpoch)))return;
  bool any=false;
  for(auto p:in.ring){
   if((p.hr&&!hrValid(p.hr))||(p.oxygen&&(!p.hr||!oxValid(p.oxygen))))return;
   any|=p.hr!=0;
  }
  if(any&&!in.lastResult)return;
  j_=in;observe(now);
 }
 bool observe(uint64_t now){
  if(!clockValid(now)){reset(0);return false;}
  if(!j_.lastEpoch||now<j_.lastEpoch||now-j_.lastEpoch>=Slots*Period){reset(now);return true;}
  const uint32_t old=j_.lastEpoch/Period,next=uint32_t(now/Period);
  for(uint32_t q=old+1;q<=next;++q)j_.ring[q%Slots]=Point{};
  j_.lastEpoch=uint32_t(now);return true;
 }
 // Only a *published*, verified background result from the 15-min schedule
 // is eligible. A duplicate cached result cannot fill a later empty quarter.
 // A missing oxygen estimate leaves that series empty without losing HR.
 bool accept(uint64_t now,uint64_t resultEpoch,unsigned interval,unsigned hr,unsigned oxygen,bool valid){
  if(!observe(now)||interval!=15||!valid||!hrValid(hr)||!clockValid(resultEpoch)||
     resultEpoch>now||resultEpoch<j_.notBefore||resultEpoch<=j_.lastResult||
     now-resultEpoch>=Slots*Period)return false;
  const uint32_t q=uint32_t(resultEpoch/Period);
  if(uint32_t(now/Period)-q>=Slots)return false;
  Point &p=j_.ring[q%Slots];if(p.hr)return false;
  p.hr=uint8_t(hr);p.oxygen=oxValid(oxygen)?uint8_t(oxygen):0;
  j_.lastResult=uint32_t(resultEpoch);return true;
 }
 View view()const{
  View v{};if(!clockValid(j_.lastEpoch))return v;v.clockKnown=true;
  const uint32_t q=j_.lastEpoch/Period;
  for(unsigned i=0;i<Slots;++i)v.points[i]=j_.ring[(q-(Slots-1-i))%Slots];
  return v;
 }
 Journal journal()const{Journal j=j_;j.magic=Magic;j.crc=checksum(j);return j;}
};
inline bool sameView(const View&a,const View&b){return a.clockKnown==b.clockKnown&&!std::memcmp(a.points,b.points,sizeof a.points);}
}} // namespace
