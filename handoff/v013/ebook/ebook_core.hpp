#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace watchy_ebook {
constexpr unsigned Rows=11,Cols=24,History=64;
constexpr uint32_t LayoutId=0x52454132u; // immersive layout; independently keyed bookmarks
constexpr uint32_t MaxBook=64u*1024u*1024u;
struct Cell{uint32_t cp=0; uint8_t column=0;};
struct Row{Cell cells[Cols];uint8_t count=0;};
struct Page{Row rows[Rows];uint32_t start=0,next=0;bool error=false;};
// Reader contract: bool byte(uint32_t, uint8_t&), false only on I/O failure.
template<class R> bool rune(R& r,uint32_t size,uint32_t& off,uint32_t& cp){
 uint8_t a;if(off>=size||!r.byte(off++,a))return false;
 if(a<128){cp=a;return true;}
 unsigned n=0;uint32_t min=0;
 if(a>=0xc2&&a<=0xdf){n=1;cp=a&31;min=0x80;}else if(a>=0xe0&&a<=0xef){n=2;cp=a&15;min=0x800;}else if(a>=0xf0&&a<=0xf4){n=3;cp=a&7;min=0x10000;}else{cp=0xfffd;return true;}
 while(n--){if(off>=size){cp=0xfffd;return true;}uint8_t b;if(!r.byte(off,b))return false;if((b&192)!=128){cp=0xfffd;return true;}++off;cp=(cp<<6)|(b&63);}
 if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))cp=0xfffd;return true;
}
inline unsigned width(uint32_t c){return c<128?1:2;}
template<class R> bool page(R&r,uint32_t size,uint32_t start,Page& out){
 out=Page{};out.start=start;out.next=start;
 if(start>=size||size>MaxBook)return false;
 uint32_t pos=start; unsigned row=0,col=0; unsigned budget=4096;
 // Reduce indentation only at actual source line boundaries, never after an
 // automatic wrap or at an arbitrary continuation-page offset.
 bool logicalStart=start==0;
 if(start){uint8_t prev=0;if(!r.byte(start-1,prev)){out.error=true;return false;}
  logicalStart=prev==10||prev==13;
  if(!logicalStart&&start>=3&&(prev==0xa8||prev==0xa9)){
   uint8_t a=0,b=0;if(!r.byte(start-3,a)||!r.byte(start-2,b)){out.error=true;return false;}
   logicalStart=a==0xe2&&b==0x80;
  }
 }
 while(pos<size&&row<Rows&&budget--){
  uint32_t begin=pos,cp;if(!rune(r,size,pos,cp)){out.error=true;return false;}
  if(begin==0&&cp==0xfeff)continue;
  if(cp==13){if(pos<size){uint8_t b;if(!r.byte(pos,b)){out.error=true;return false;}if(b==10)++pos;}cp=10;}
  if(cp==10||cp==0x2028||cp==0x2029){++row;col=0;logicalStart=true;continue;}
  if(logicalStart&&(cp==32||cp==9||cp==0x3000)){
   const unsigned w=cp==32?1:2;
   if(col<2)col=(col+w>2)?2:col+w;
   continue;
  }
  logicalStart=false;
  if(cp==9)cp=32;
  if(cp<32||cp==127||(cp>=0x80&&cp<=0x9f)||(cp>=0x202a&&cp<=0x202e)||(cp>=0x2066&&cp<=0x2069))cp=32;
  unsigned w=width(cp);
  if(col+w>Cols){if(++row>=Rows){pos=begin;break;}col=0;}
  auto& line=out.rows[row];line.cells[line.count++]={cp,uint8_t(col)};col+=w;
 }
 out.next=pos;return pos>start;
}
struct Trail{
 uint32_t offset=0, prior[History]{};uint8_t count=0;
 void forward(uint32_t n){if(n<=offset)return;if(count==History){memmove(prior,prior+1,(History-1)*4);--count;}prior[count++]=offset;offset=n;}
 bool backward(){if(!count)return false;offset=prior[--count];return true;}
 bool valid(uint32_t size)const{if(offset>=size||count>History)return false;for(unsigned i=0;i<count;++i)if(prior[i]>=offset||(i&&prior[i]<=prior[i-1]))return false;return true;}
};
inline uint32_t hash(uint32_t h,const void* data,size_t n){auto p=static_cast<const uint8_t*>(data);while(n--){h^=*p++;h*=16777619u;}return h;}
inline uint32_t crc(const void* data,size_t n){auto p=static_cast<const uint8_t*>(data);uint32_t c=~0u;while(n--){c^=*p++;for(unsigned k=0;k<8;++k)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return ~c;}
struct Bookmark{uint32_t magic=0x57454231u,identity=0,size=0,seq=0;Trail trail{};uint32_t checksum=0;void seal(){checksum=crc(this,offsetof(Bookmark,checksum));}bool valid(uint32_t id,uint32_t sz)const{return magic==0x57454231u&&identity==id&&size==sz&&seq&&trail.valid(sz)&&checksum==crc(this,offsetof(Bookmark,checksum));}};
inline bool txtName(const char* s){size_t n=strlen(s);if(n<5||n>95||s[0]=='.')return false;for(size_t i=0;i<n;++i)if(s[i]=='/'||s[i]=='\\'||uint8_t(s[i])<32)return false;
 const char* t=s+n-4;return t[0]=='.'&&(t[1]=='t'||t[1]=='T')&&(t[2]=='x'||t[2]=='X')&&(t[3]=='t'||t[3]=='T');}
}
