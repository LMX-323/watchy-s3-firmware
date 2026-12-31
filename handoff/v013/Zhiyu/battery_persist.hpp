#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace lab { namespace batpersist {
// Fixed little-endian format. Commit marker always written last. No erase,
// repair or reuse of incomplete records. Export recovers the valid prefix.
constexpr size_t Slot=64,Payload=40,Capacity=2048,Bytes=Slot*Capacity;
constexpr uint32_t Magic=0x31544c42,Commit=0x5a0ff0a5;
enum class Kind:uint8_t {Begin=1,Sample=2,End=3};
enum class Scan:uint8_t {Blank,Ready,Closed,Torn,Fault,Full};
inline void put(uint8_t*p,uint32_t v){for(int i=0;i<4;i++)p[i]=uint8_t(v>>(8*i));}
inline uint32_t get(const uint8_t*p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
inline uint32_t crc(const uint8_t*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return ~c;}
inline bool blank(const uint8_t*p){for(size_t i=0;i<Slot;i++)if(p[i]!=0xff)return false;return true;}
inline void record(uint8_t*p,Kind k,uint32_t seq,const void*data,size_t n){memset(p,0,Slot);put(p,Magic);put(p+4,seq);p[8]=uint8_t(k);p[9]=uint8_t(n);if(n)memcpy(p+12,data,n);put(p+52,crc(p,52));put(p+56,~get(p+52));put(p+60,Commit);}
inline bool valid(const uint8_t*p,uint32_t seq){return get(p)==Magic&&get(p+4)==seq&&p[8]>=1&&p[8]<=3&&p[9]<=Payload&&get(p+52)==crc(p,52)&&get(p+56)==~get(p+52)&&get(p+60)==Commit;}
template<class IO> class Log {
 IO& io_; size_t count_=0; Scan state_=Scan::Fault;
 public:
 explicit Log(IO&io):io_(io){}
 size_t count()const{return count_;} Scan state()const{return state_;}
 Scan scan(){count_=0;state_=Scan::Blank;uint8_t p[Slot];for(size_t i=0;i<Capacity;i++){
   if(!io_.read(i*Slot,p,Slot))return state_=Scan::Fault;
   if(blank(p))return state_=i?Scan::Ready:Scan::Blank;
   if(!valid(p,uint32_t(i+1)) || ((i==0)!=(p[8]==uint8_t(Kind::Begin))))return state_=Scan::Torn;
   ++count_;if(p[8]==uint8_t(Kind::End))return state_=Scan::Closed;
 }return state_=Scan::Full;}
 bool matchesBegin(const void*data,size_t n){uint8_t p[Slot];return n<=Payload&&read(0,p)&&p[8]==uint8_t(Kind::Begin)&&p[9]==n&&!memcmp(p+12,data,n);}
 bool read(size_t i,uint8_t*p){return i<count_&&io_.read(i*Slot,p,Slot)&&valid(p,uint32_t(i+1));}
 bool append(Kind k,const void*data,size_t n){
   if(n>Payload || count_>=Capacity || (count_==0)!=(k==Kind::Begin) || (state_!=Scan::Blank&&state_!=Scan::Ready))return false;
   // Never consume the final slot for another data row: reserve End.
   if(count_==Capacity-1 && k!=Kind::End)return false;
   uint8_t p[Slot],check[Slot];const size_t offset=count_*Slot;
   if(!io_.read(offset,check,Slot)||!blank(check)){state_=Scan::Torn;return false;}
   record(p,k,uint32_t(count_+1),data,n);
   if(!io_.write(offset,p,60)||!io_.sync()||!io_.write(offset+60,p+60,4)||!io_.sync()||!io_.read(offset,check,Slot)||!valid(check,uint32_t(count_+1))){state_=Scan::Torn;return false;}
   ++count_;state_=k==Kind::End?Scan::Closed:Scan::Ready;return true;
 }
};
}}

