#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace watchy_music {
constexpr size_t kM3uPath=256; // absolute card path including leading slash, NUL
constexpr size_t kM3uName=96;  // playlist stem including NUL
constexpr size_t kM3uLineCap=264; // room for BOM, ../, CR, NUL beyond path limit
constexpr size_t kM3uDrainLimit=4096; // fail closed on malicious unterminated line
namespace m3u_detail {
inline bool sep(char c){return c=='/'||c=='\\';}
inline char lower(char c){return c>='A'&&c<='Z'?char(c+('a'-'A')):c;}
inline bool equalNoCase(const char* p,size_t n,const char* lit){
 size_t k=0;while(lit[k]){if(k>=n||lower(p[k])!=lower(lit[k]))return false;++k;}return k==n;
}
inline bool suffix(const char* p,size_t n,const char* ext){const size_t k=std::strlen(ext);return n>=k&&equalNoCase(p+n-k,k,ext);}
// Bounded C-string input. No scan outside the documented maximum.
inline size_t boundedLen(const char* p,size_t cap){if(!p)return cap;size_t n=0;while(n<cap&&p[n])++n;return n;}
// Strict scalar UTF-8. Reject C0/C1 controls, DEL, BOM inside a name, line
// separators and bidi override/isolation controls; never accept NUL or overlong.
inline size_t scalar(const char* p,size_t n){
 if(!n)return 0;
 const uint8_t c=uint8_t(p[0]);if(c<128)return c>=32&&c!=127?1:0;
 unsigned extra=0;uint32_t v=0,min=0;
 if(c>=0xc2&&c<=0xdf){extra=1;v=c&31u;min=0x80;}
 else if(c>=0xe0&&c<=0xef){extra=2;v=c&15u;min=0x800;}
 else if(c>=0xf0&&c<=0xf4){extra=3;v=c&7u;min=0x10000;}
 else return 0;
 if(n<=extra)return 0;
 for(unsigned i=1;i<=extra;++i){const uint8_t b=uint8_t(p[i]);if((b&0xc0u)!=0x80u)return 0;v=(v<<6)|(b&63u);}
 if(v<min||v>0x10ffff||(v>=0xd800&&v<=0xdfff)||(v>=0x80&&v<=0x9f)||v==0xfeff||
    v==0x2028||v==0x2029||(v>=0x202a&&v<=0x202e)||(v>=0x2066&&v<=0x2069))return 0;
 return extra+1;
}
inline bool validUtf8(const char*p,size_t n){for(size_t i=0;i<n;){const size_t k=scalar(p+i,n-i);if(!k)return false;i+=k;}return n!=0;}
inline bool systemComponent(const char*p,size_t n){
 const char* blocked[]={"System Volume Information","$RECYCLE.BIN","RECYCLED","RECYCLER","LOST.DIR","__MACOSX"};
 for(const char* x:blocked)
  if(equalNoCase(p,n,x))return true;
 return n==9&&equalNoCase(p,6,"FOUND.")&&p[6]>='0'&&p[6]<='9'&&p[7]>='0'&&p[7]<='9'&&p[8]>='0'&&p[8]<='9';
}
inline bool component(const char*p,size_t n){
 // FAT aliases can erase trailing spaces/dots. Leading ASCII space is also
 // excluded so a hidden component cannot be disguised by a blank prefix.
 if(!p||!n||p[0]=='.'||p[0]==' '||p[n-1]==' '||p[n-1]=='.'||systemComponent(p,n)||!validUtf8(p,n))return false;
 for(size_t i=0;i<n;++i){const char c=p[i];if(sep(c)||c=='<'||c=='>'||c==':'||c=='"'||c=='|'||c=='?'||c=='*')return false;}
 return true;
}
inline bool trackExt(const char*p,size_t n){return n>4&&(suffix(p,n,".wav")||suffix(p,n,".mp3"));}
// If the underlying reader exposes its current position and size, distinguish
// premature I/O failure from a genuine EOF. Arduino File supports both.
template<class R> auto trueEnd(R&r,int)->decltype(r.position(),r.size(),bool()){return r.position()>=r.size();}
template<class R> bool trueEnd(R&,long){return true;}
}
// Accept basename only. Caller may strip the directory prefix from File.name().
inline bool playlistName(const char* filename,char* stem,size_t cap){
 if(!stem||!cap)return false;
 const size_t n=m3u_detail::boundedLen(filename,kM3uName+5);
 if(n<6||n>=kM3uName+5||!m3u_detail::suffix(filename,n,".m3u8")||!m3u_detail::component(filename,n)||
    !m3u_detail::component(filename,n-5)||n-5>=cap){stem[0]=0;return false;}
 std::memmove(stem,filename,n-5);stem[n-5]=0;return true;
}
// Watch206 entries are card-relative: ../Music/x, ./Music/x, /Music/x, or
// Music/x. Accept a single leading parent from /Playlists (no other parents),
// normalize slash/backslash to '/', and preserve exact component case/UTF-8.
// Accept any safe location on the card, not hidden/system directories or URLs.
// No URI decoding, filesystem probing, allocation, or writing. Input and output
// may alias; only fully validated paths are copied to output.
inline bool normalizeM3u(char* line,char* out,size_t cap){
 if(!out||!cap)return false;
 auto reject=[&](){out[0]=0;return false;};
 if(!line)return reject();
 size_t n=m3u_detail::boundedLen(line,kM3uLineCap);if(n>=kM3uLineCap)return reject();
 const char* p=line;
 if(n>=3&&uint8_t(p[0])==0xef&&uint8_t(p[1])==0xbb&&uint8_t(p[2])==0xbf){p+=3;n-=3;}
 if(n&&p[n-1]=='\n')--n;if(n&&p[n-1]=='\r')--n;
 while(n&&*p==' '){++p;--n;}while(n&&p[n-1]==' ')--n;
 if(!n||p[0]=='#')return reject();
 // Permit just one leading './', optionally followed by one '../'.
 bool dot=false;
 if(n>=2&&p[0]=='.'&&m3u_detail::sep(p[1])){p+=2;n-=2;dot=true;}
 if(n>=3&&p[0]=='.'&&p[1]=='.'&&m3u_detail::sep(p[2])){p+=3;n-=3;}
 else if(!dot&&n&&m3u_detail::sep(p[0])){++p;--n;}
 if(!n||m3u_detail::sep(p[0])||m3u_detail::sep(p[n-1])||!m3u_detail::trackExt(p,n)||n+1>=kM3uPath||n+1>=cap)return reject();
 char local[kM3uPath];local[0]='/';size_t at=0;
 for(size_t i=0;i<=n;++i){
  if(i==n||m3u_detail::sep(p[i])){
    if(!m3u_detail::component(p+at,i-at))return reject();
    at=i+1;
  }
  if(i<n)local[i+1]=m3u_detail::sep(p[i])?'/':p[i];
 }
 local[n+1]=0;std::memmove(out,local,n+2);return true;
}
// Display only basename; copy whole UTF-8 scalar values and never split a
// multi-byte glyph. Keep extension. Invalid input clears destination.
inline bool copyDisplay(const char* pathOrName,char* out,size_t cap){
 if(!out||!cap)return false;
 const size_t n=m3u_detail::boundedLen(pathOrName,kM3uLineCap);
 if(!n||n>=kM3uLineCap||!m3u_detail::validUtf8(pathOrName,n)){out[0]=0;return false;}
 size_t at=0;for(size_t i=0;i<n;++i)if(m3u_detail::sep(pathOrName[i]))at=i+1;
 if(at>=n){out[0]=0;return false;}
 size_t k=0;while(at+k<n){const size_t next=m3u_detail::scalar(pathOrName+at+k,n-at-k);if(!next||k+next>=cap)break;k+=next;}
 if(!k){out[0]=0;return false;}std::memmove(out,pathOrName+at,k);out[k]=0;return true;
}
enum class M3uLine:uint8_t {Line,End,TooLong,Invalid,IoError};
// Reader must offer read() returning a byte or -1, optionally size/position.
// Invalid/TooLong always consume the entire line. IoError is terminal (caller
// must stop the playlist scan), in particular an overlong unbroken input cannot
// be treated as the start of another valid path on a later call.
template<class R> M3uLine readM3uLine(R& r,char* out,size_t cap){
 if(!out||cap<2)return M3uLine::IoError;
 out[0]=0;size_t used=0,seen=0;bool tooLong=false,invalid=false;
 for(;;){
   const int b=r.read();
   if(b<0){if(!m3u_detail::trueEnd(r,0)){out[0]=0;return M3uLine::IoError;}if(!seen)return M3uLine::End;break;}
   if(b=='\n')break;
   if(++seen>kM3uDrainLimit){out[0]=0;return M3uLine::IoError;}
   if(b==0||b>255){invalid=true;continue;}
   if(used>=cap-1){tooLong=true;continue;}out[used++]=char(b);
 }
 if(tooLong||invalid){out[0]=0;return tooLong?M3uLine::TooLong:M3uLine::Invalid;}
 if(used&&out[used-1]=='\r')--used;
 out[used]=0;return M3uLine::Line;
}
}
