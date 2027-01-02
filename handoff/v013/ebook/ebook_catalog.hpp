#pragma once
#include "ebook_core.hpp"
#include <cstdio>
namespace watchy_ebook {
constexpr uint32_t IndexMagic=0x31494357u; // WCI1, little endian
constexpr unsigned MaxChapters=9999,MaxMarks=32;
struct IndexHeader{
 uint32_t magic=IndexMagic,version=1,size=0,signature=0,characters=0,count=0,checksum=0;
 void seal(){checksum=crc(this,offsetof(IndexHeader,checksum));}
 bool valid(uint32_t n,uint32_t sig,uint32_t fileBytes)const{
  return magic==IndexMagic&&version==1&&size==n&&signature==sig&&characters<=size&&count<=MaxChapters&&
   fileBytes==sizeof(IndexHeader)+count*104u&&checksum==crc(this,offsetof(IndexHeader,checksum));
 }
};
struct IndexEntry{
 uint32_t offset=0;char title[96]{};uint32_t checksum=0;
 void seal(){checksum=crc(this,offsetof(IndexEntry,checksum));}
 bool valid(uint32_t n)const{
  return offset<n&&title[0]&&memchr(title,0,sizeof title)&&checksum==crc(this,offsetof(IndexEntry,checksum));
 }
};
static_assert(sizeof(IndexHeader)==28&&sizeof(IndexEntry)==104,"portable WCI layout");
struct UserMark{
 uint32_t magic=0x314d4257u,identity=0,size=0,offset=0,seq=0,checksum=0;
 void seal(){checksum=crc(this,offsetof(UserMark,checksum));}
 bool valid(uint32_t id,uint32_t sz,unsigned n)const{return magic==0x314d4257u&&identity==id&&size==sz&&offset<sz&&seq==n&&checksum==crc(this,offsetof(UserMark,checksum));}
};
template<class R> bool signature(R&r,uint32_t size,uint32_t&out){
 out=2166136261u;uint8_t b;
 for(uint32_t j=0;j<size&&j<64;++j){if(!r.byte(j,b))return false;out=hash(out,&b,1);}
 for(uint32_t j=size>64?size-64:0;j<size;++j){if(!r.byte(j,b))return false;out=hash(out,&b,1);}
 return true;
}
inline bool continuation(uint8_t b){return (b&0xc0u)==0x80u;}
template<class R> bool offsetValid(R&r,uint32_t n,uint32_t offset){uint8_t b;return offset<n&&r.byte(offset,b)&&!continuation(b);}
inline void stripTxt(const char*name,char*out,size_t cap){
 if(!cap)return;const size_t n=strlen(name),len=txtName(name)?n-4:n;size_t keep=len<cap-1?len:cap-1;
 while(keep&&keep<len&&continuation(uint8_t(name[keep])))--keep;
 memcpy(out,name,keep);out[keep]=0;
}
inline void appendRune(char*out,size_t cap,size_t& used,uint32_t cp){
 unsigned n=cp<0x80?1:cp<0x800?2:cp<0x10000?3:4;if(used+n>=cap)return;
 if(n==1)out[used++]=char(cp);else{
  char b[4];for(unsigned i=n-1;i>0;--i){b[i]=char(0x80|(cp&63));cp>>=6;}
  b[0]=char((n==2?0xc0:n==3?0xe0:0xf0)|cp);memcpy(out+used,b,n);used+=n;
 }out[used]=0;
}
template<class R> bool snippet(R&r,uint32_t size,uint32_t offset,char*out,size_t cap){
 if(!cap)return false;out[0]=0;size_t used=0;unsigned glyphs=0,scanned=0;uint32_t pos=offset;
 while(pos<size&&glyphs<24&&scanned++<128){uint32_t cp;if(!rune(r,size,pos,cp))return false;
  if(cp<=32||cp==0x3000||cp==0xfeff||cp==0x2028||cp==0x2029){if(glyphs&&out[used-1]!=' '){if(used+1>=cap)break;out[used++]=' ';out[used]=0;}continue;}
  if(used+4>=cap)break;appendRune(out,cap,used,cp);++glyphs;
 }while(used&&out[used-1]==' ')out[--used]=0;return true;
}
enum class Screen:uint8_t{Shelf,Reading,Detail,Hundreds,Tens,Chapters,Marks,Delete};
inline unsigned groupCount(unsigned count,unsigned per){return (count+per-1)/per;}
inline unsigned groupEnd(unsigned count,unsigned start,unsigned per){return start+per<count?start+per:count;}
class HoldKey{
 uint8_t holding_=0;uint32_t since_=0;bool blocked_=false;
public:
 void reset(){holding_=0;blocked_=false;}
 uint8_t route(uint8_t key,uint8_t raw,uint32_t now){
  if(blocked_){if(!raw)blocked_=false;return 0;}
  if(holding_){
   if(raw!=holding_){const uint8_t old=holding_;holding_=0;if(raw){blocked_=true;return 0;}return old;}
   if(uint32_t(now-since_)>=500u){const uint8_t out=holding_|0x80u;holding_=0;blocked_=true;return out;}
   return 0;
  }
  if(key==1||key==2){if(raw==key){holding_=key;since_=now;return 0;}return raw?0:key;}
  return key==4||key==8?key:0;
 }
};
}
