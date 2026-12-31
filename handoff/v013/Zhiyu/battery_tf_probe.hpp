#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace lab { namespace batprobe {
inline uint16_t u16(const uint8_t*p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
inline uint32_t u32(const uint8_t*p){return uint32_t(u16(p))|uint32_t(u16(p+2))<<16;}
inline uint64_t u64(const uint8_t*p){return uint64_t(u32(p))|uint64_t(u32(p+4))<<32;}
struct FS{const char* type="unknown";uint64_t total=0;};
inline FS boot(const uint8_t*p,uint64_t available){
 if(p[510]!=0x55||p[511]!=0xaa)return {};
 if(!memcmp(p+3,"EXFAT   ",8)){const unsigned shift=p[108];const uint64_t sectors=u64(p+72);if(shift>=9&&shift<=12&&sectors&&sectors<=available/(1ULL<<shift))return {"exFAT-candidate",sectors<<shift};return {};}
 const unsigned b=u16(p+11),spc=p[13],res=u16(p+14),fats=p[16];const uint32_t n=u16(p+19)?u16(p+19):u32(p+32),sz=u16(p+22)?u16(p+22):u32(p+36);
 if((b!=512&&b!=1024&&b!=2048&&b!=4096)||!spc||(spc&(spc-1))||!res||!fats||fats>2||!n||!sz||uint64_t(n)*b>available)return {};
 const uint64_t overhead=uint64_t(res)+uint64_t(fats)*sz+(uint64_t(u16(p+17))*32+b-1)/b;if(overhead>=n)return {};
 const uint64_t clusters=(n-overhead)/spc;return {clusters<4085?"FAT12-candidate":clusters<65525?"FAT16-candidate":"FAT32-candidate",uint64_t(n)*b};
}
inline bool partition(const uint8_t*p,uint64_t sectors,uint32_t&start,uint32_t&count){
 if(p[510]!=0x55||p[511]!=0xaa)return false;
 for(unsigned i=0;i<4;i++){const auto*e=p+446+i*16;const uint8_t t=e[4];if(t!=1&&t!=4&&t!=6&&t!=7&&t!=0xb&&t!=0xc&&t!=0xe)continue;
   const uint32_t a=u32(e+8),n=u32(e+12);if(a&&n&&a<sectors&&n<=sectors-a){start=a;count=n;return true;}}
 return false;
}
struct Result {bool card=false;uint64_t bytes=0;const char*cardType="unknown";FS fs{};int error=0,releaseError=0;unsigned stage=0,ms=0;};
// Capability-limited backend: only init, sector reads and release. No mount,
// free-space query, directory enumeration, filesystem write/repair or format.
template<class Raw> Result probe(Raw& raw){Result r;const uint32_t clock=raw.time();r.stage=1;r.error=raw.begin();if(!r.error){r.stage=2;r.error=raw.identify(r.bytes,r.cardType);r.card=!r.error&&r.bytes>=512;}
 uint8_t data[512]{};if(r.card){r.stage=3;r.error=raw.read(0,data);if(!r.error){r.fs=boot(data,r.bytes);uint32_t first=0,count=0;if(!r.fs.total&&partition(data,r.bytes/512,first,count)){r.stage=4;r.error=raw.read(first,data);if(!r.error)r.fs=boot(data,uint64_t(count)*512);}}}
 const int close=raw.end();r.releaseError=close;if(!r.error&&close){r.stage=5;r.error=close;}r.ms=raw.time()-clock;return r;}
}}

