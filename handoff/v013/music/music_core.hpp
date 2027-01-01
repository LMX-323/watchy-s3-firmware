#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace watchy_music {
// Fixed memory playlist and RIFF PCM validation. No audio decode beyond PCM.
constexpr unsigned kPlaylists=16,kTracks=24,kName=48,kPath=96;
constexpr uint32_t kRate=44100;
struct Wav {uint32_t offset=0,length=0,rate=0;uint16_t channels=0;};
inline uint16_t u16(const uint8_t*p){return uint16_t(p[0]|uint16_t(p[1])<<8);}
inline uint32_t u32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
// Reader supports size(), seek(offset), read(buffer,n). Strict RIFF boundaries,
// arbitrary metadata chunks skipped by seek (bounded), no untrusted allocation.
template<class R> bool parseWav(R& f,Wav& out){
 out={};uint8_t h[16];const uint64_t size=f.size();
 if(size<44||size>UINT32_MAX||!f.seek(0)||f.read(h,12)!=12||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4))return false;
 const uint64_t end=uint64_t(u32(h+4))+8;if(end>size||end<44)return false;
 bool fmt=false,data=false;uint32_t p=12;
 for(unsigned iter=0;iter<64&&uint64_t(p)+8<=end;++iter){
  if(!f.seek(p)||f.read(h,8)!=8)return false;
  uint32_t n=u32(h+4);uint64_t next=uint64_t(p)+8+n+(n&1u);if(next>end)return false;
  if(!memcmp(h,"fmt ",4)){
   if(fmt||n<16||!f.seek(p+8)||f.read(h,16)!=16)return false;
   if(u16(h)!=1||u16(h+2)<1||u16(h+2)>2||u32(h+4)!=kRate||u16(h+14)!=16)return false;
   out.channels=u16(h+2);out.rate=u32(h+4);
   if(u16(h+12)!=out.channels*2||u32(h+8)!=out.rate*out.channels*2)return false;
   fmt=true;
  }else if(!memcmp(h,"data",4)){
   if(data||!fmt||!n||n%(out.channels*2))return false;
   out.offset=p+8;out.length=n;data=true;
  }
  p=uint32_t(next);
  if(data&&fmt)return f.seek(out.offset);
 }
 return false;
}
// Legacy numeric folders retain simple safe ASCII file names; shared M3U
// has its own UTF-8 path parser.
inline bool trackName(const char* s){
 if(!s)return false;const size_t n=strlen(s);if(n<5||n>=kName||s[0]=='.')return false;
 auto lo=[](char c){return c>='A'&&c<='Z'?char(c+32):c;};
 const char* ext=s+n-4;if(ext[0]!='.'||!((lo(ext[1])=='w'&&lo(ext[2])=='a'&&lo(ext[3])=='v')||(lo(ext[1])=='m'&&lo(ext[2])=='p'&&ext[3]=='3')))return false;
 for(size_t i=0;i<n;i++){unsigned c=(unsigned char)s[i];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c==' '||c=='_'||c=='-'||c=='.'))return false;}
 return strstr(s,"..")==nullptr;
}
// UTF-8 safe glyph bounding delegated to ordinary preview renderer. Reject control,
// malformed UTF-8, overlong, surrogate and out of Unicode scalar range.
inline bool label(const char*s){if(!s)return false;size_t n=strlen(s);if(!n||n>=kName)return false;
 for(size_t i=0;i<n;){uint8_t c=uint8_t(s[i++]);if(c<32||c==127)return false;if(c<128)continue;
  unsigned more;uint32_t v,min;
  if(c>=0xC2&&c<=0xDF){more=1;v=c&31;min=0x80;}else if(c>=0xE0&&c<=0xEF){more=2;v=c&15;min=0x800;}else if(c>=0xF0&&c<=0xF4){more=3;v=c&7;min=0x10000;}else return false;
  if(i+more>n)return false;while(more--){c=uint8_t(s[i++]);if((c&0xC0)!=0x80)return false;v=(v<<6)|(c&63);}if(v<min||v>0x10FFFF||(v>=0xD800&&v<=0xDFFF))return false;
 }return true;}
inline uint32_t crc(const uint8_t* data,size_t n){uint32_t v=0xffffffffu;while(n--){v^=*data++;for(unsigned i=0;i<8;i++)v=(v>>1)^((v&1)?0xedb88320u:0);}return ~v;}
inline int16_t attenuate(int16_t v){return int16_t(int32_t(v)/12);}
inline void stereo(const uint8_t* raw,size_t frames,uint16_t channels,int16_t*out){
 for(size_t i=0;i<frames;i++){const uint8_t*p=raw+i*channels*2;out[i*2]=attenuate(int16_t(u16(p)));out[i*2+1]=channels==2?attenuate(int16_t(u16(p+2))):out[i*2];}
}
}
