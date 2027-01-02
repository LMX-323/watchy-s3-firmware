#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

namespace watchy_tf {
constexpr size_t Path=240, Chunk=384;
constexpr uint32_t MaxFile=128u*1024u*1024u;
constexpr uint32_t IdleMs=30000, MaxMs=60u*60u*1000u;
inline uint32_t crc(uint32_t c,const void* p,size_t n){
 const uint8_t* b=(const uint8_t*)p;
 while(n--){c^=*b++;for(int i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320u:0);}
 return c;
}
inline int nix(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
inline bool decode(const char*in,uint8_t*out,size_t cap,size_t&n){
 size_t z=strlen(in);n=z/2;if(z%2||n>cap)return false;
 for(size_t i=0;i<n;i++){int a=nix(in[2*i]),b=nix(in[2*i+1]);if(a<0||b<0)return false;out[i]=uint8_t(a*16+b);}return true;
}
inline void encode(const uint8_t*in,size_t n,char*out){
 const char hex[]="0123456789abcdef";for(size_t i=0;i<n;i++){out[2*i]=hex[in[i]>>4];out[2*i+1]=hex[in[i]&15];}out[2*n]=0;
}
// New uploads use a 128-bit token; the old 32-bit form remains only for
// explicit host recovery of previously saved parts.
inline bool resumeToken(const char*p,char*out){
 if(!p)return false;
 const size_t n=strlen(p);if(n!=8&&n!=32)return false;
 const char hex[]="0123456789abcdef";
 for(size_t i=0;i<n;++i){const int v=nix(p[i]);if(v<0)return false;out[i]=hex[v];}
 out[n]=0;return true;
}
inline bool number(const char*p,uint32_t&v,unsigned base=10){
 if(!p||!*p||*p=='+'||*p=='-')return false;
 uint64_t n=0;for(;*p;p++){int a=nix(*p);if(a<0||unsigned(a)>=base)return false;n=n*base+a;if(n>UINT32_MAX)return false;}v=uint32_t(n);return true;
}
inline bool utf8(const unsigned char*p){
 while(*p){unsigned c=*p++,n=0,v=0;if(c<0x80)continue;
 if(c>=0xc2&&c<=0xdf){n=1;v=c&31;}else if(c>=0xe0&&c<=0xef){n=2;v=c&15;}else if(c>=0xf0&&c<=0xf4){n=3;v=c&7;}else return false;
 for(unsigned i=0;i<n;i++){if((*p&0xc0)!=0x80)return false;v=(v<<6)|(*p++&63);}
 if((n==2&&v<0x800)||(n==3&&v<0x10000)||v>0x10ffff||(v>=0xd800&&v<=0xdfff)||v==0x2028||v==0x2029)return false;
 }return true;
}
inline bool extension(const char*p){
 const char* e=strrchr(p,'.');if(!e)return false;
 const char* ex[]={".txt",".wci",".m3u",".m3u8",".mp3",".wav",".csv",".bin",".log",".json",".ppg",".dat"};
 for(const char*s:ex)if(!strcasecmp(e,s))return true;
 return false;
}
inline bool rootDir(const char*p,size_t n){
 const char* allowed[]={"Books","Music","Playlists","watchy_music","Logs","WatchyLogs","PPG","watchy_ppg","watchy_steps","watchy_battery","Recordings","Diagnostics","Lab","PPGLOG","STEPLOG"};
 for(auto a:allowed)if(strlen(a)==n&&!strncasecmp(p,a,n))return true;
 return false;
}
inline bool safe(const char* p,bool dir){
 if(!p||p[0]!='/'||strlen(p)>Path||!utf8((const unsigned char*)p))return false;
 if(!p[1]) return dir;
 const char* begin=p+1;unsigned depth=0;bool first=true;
 while(*begin){
  const char*end=strchr(begin,'/');size_t n=end?size_t(end-begin):strlen(begin);
  if(!n||n>128||begin[0]=='.'||begin[n-1]=='.'||begin[0]==' '||begin[n-1]==' ')return false;
  for(size_t i=0;i<n;i++){unsigned c=(unsigned char)begin[i];if(c<32||c==127||strchr("\\:*?\"<>|~",c))return false;}
  if(++depth>8)return false;
  if(first){if((end||dir)&&!rootDir(begin,n))return false;first=false;}
  if(!end)break;
  begin=end+1;if(!*begin)return false;
 }
 return dir||extension(p);
}
inline bool pathHex(const char*h,char*p,bool dir){
 size_t n=0;if(!decode(h,(uint8_t*)p,Path,n)||memchr(p,0,n))return false;p[n]=0;return safe(p,dir);
}
inline bool absent(const char*p){struct stat st{}; return ::stat(p,&st)!=0&&errno==ENOENT;}
inline bool regular(const char*p,uint32_t&n){
 struct stat st{};if(::stat(p,&st)||!S_ISREG(st.st_mode)||st.st_size<0||uint64_t(st.st_size)>MaxFile)return false;n=uint32_t(st.st_size);return true;
}
class Core {
public:
 enum class Mode{None,Upload,Verify,Download,DeleteCheck,ResumeCheck,ResumeReady};
private:
 char root_[Path+1], final_[2*Path+20]{}, temp_[2*Path+20]{};
 uint8_t work_[4096]{};
 FILE*f_=nullptr;Mode mode_=Mode::None;uint32_t size_=0,pos_=0,wanted_=0,c_=~0u,seed_=0;
 uint32_t prevPos_=UINT32_MAX,prevCRC_=0,prevLen_=0,resumeBytes_=0;
 bool active_=false;uint32_t started_=0,last_=0;
 bool full(const char*p,char*b){return snprintf(b,2*Path+20,"%s%s",root_,p)<int(2*Path+20);}
 bool closeFile(){if(!f_)return true;bool ok=fclose(f_)==0;f_=nullptr;return ok;}
 void clear(){closeFile();mode_=Mode::None;size_=pos_=resumeBytes_=0;prevPos_=UINT32_MAX;}
 bool newTemp(){
  if(!absent(final_))return false;
  const char* slash=strrchr(final_,'/');if(!slash)return false;
  for(unsigned i=0;i<32;i++){int n=snprintf(temp_,sizeof temp_,"%.*s/.watchy-upload-%08lx.part",int(slash-final_),final_,(unsigned long)(seed_+i));if(n<0||n>=int(sizeof temp_))return false;
   int fd=::open(temp_,O_WRONLY|O_CREAT|O_EXCL,0600);
   if(fd>=0){f_=fdopen(fd,"wb");if(!f_){::close(fd);return false;}return true;}
   if(errno!=EEXIST)return false;
  }return false;
 }
 bool beginRead(const char*p,Mode m,uint32_t n,uint32_t expected){
  uint32_t actual=0;if(!regular(p,actual)||actual!=n)return false;f_=fopen(p,"rb");if(!f_)return false;
  mode_=m;size_=n;pos_=0;c_=~0u;wanted_=expected;return true;
 }
 template<class Out> void finishCheck(Out out){
  bool eof=f_&&fgetc(f_)==EOF&&!ferror(f_);
  bool ok=closeFile()&&eof&&pos_==size_&&(~c_)==wanted_;
  if(mode_==Mode::Verify){
   // Exclusive create plus re-read CRC/length. FAT rename may replace, so
   // check destination again immediately under our sole storage lease.
   uint32_t actual=0;ok=ok&&regular(temp_,actual)&&actual==size_&&absent(final_)&&::rename(temp_,final_)==0;
   out(ok?"TF COMMIT OK":"TF ERR VERIFY/COMMIT");
  }else {
   uint32_t n=0;ok=ok&&regular(final_,n)&&n==size_&&::unlink(final_)==0;
   out(ok?"TF DELETE OK":"TF ERR DELETE CHECK");
  }
  clear();
 }
public:
 explicit Core(const char* mount="/sdcard"){snprintf(root_,sizeof root_,"%s",mount);}
 bool active()const{return active_;} Mode mode()const{return mode_;}
 bool expired(uint32_t now)const{return active_&&(uint32_t(now-last_)>IdleMs||uint32_t(now-started_)>MaxMs);}
 void begin(uint32_t now,uint32_t seed){clear();active_=true;started_=last_=now;seed_=seed;}
 void end(){clear();active_=false;} // incomplete files are never auto-deleted; may be inspected offline
 template<class Out> void command(char*p,uint32_t now,Out out){
  if(!active_||expired(now)){out("TF ERR SESSION");return;}last_=now;
  char* save=nullptr;char* a[6]{};unsigned count=0;
  for(char*t=strtok_r(p," ",&save);t;t=strtok_r(nullptr," ",&save)){if(count==6){out("TF ERR SYNTAX");return;}a[count++]=t;}
  const char* op=a[0];if(!op){out("TF ERR SYNTAX");return;}
  char rel[Path+1],path[2*Path+20],line[Chunk*2+128],token[33];uint32_t n=0,q=0;
  if(!strcmp(op,"ABORT")&&count==1){clear();out("TF ABORT OK");return;}
  // Explicit resumable transfer: token names only a hidden temp file.
  // Never modify an existing final file. Host must confirm the exact
  // persisted prefix CRC and length before any further bytes are written.
  if(!strcmp(op,"PUTR")&&count==5&&mode_==Mode::None&&pathHex(a[1],rel,false)&&number(a[2],n)&&n<=MaxFile&&number(a[3],q,16)&&resumeToken(a[4],token)&&full(rel,final_)){
   if(!absent(final_)){out("TF ERR EXISTS");return;}
   const char* slash=strrchr(final_,'/');if(!slash){out("TF ERR PATH");return;}
   int k=snprintf(temp_,sizeof temp_,"%.*s/.watchy-resume-%s.part",int(slash-final_),final_,token);
   if(k<0||k>=int(sizeof temp_)){out("TF ERR PATH");return;}
   if(absent(temp_)){int fd=::open(temp_,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0){out("TF ERR CREATE");return;}if(::close(fd)){out("TF ERR CREATE CLOSE");return;}}
   uint32_t actual=0;if(!regular(temp_,actual)||actual>n){out("TF ERR RESUME LENGTH");return;}
   f_=fopen(temp_,"rb");if(!f_){out("TF ERR RESUME OPEN");return;}
   size_=n;resumeBytes_=actual;pos_=0;wanted_=q;c_=~0u;mode_=Mode::ResumeCheck;prevPos_=UINT32_MAX;
   out("TF VERIFY 0");return;
  }
  if(!strcmp(op,"CHECK")&&count==1&&mode_==Mode::ResumeCheck){
   const size_t z=resumeBytes_-pos_<sizeof work_?resumeBytes_-pos_:sizeof work_;
   if(z&&fread(work_,1,z,f_)!=z){clear();out("TF ERR RESUME READ");return;}
   c_=crc(c_,work_,z);pos_+=z;
   if(pos_==resumeBytes_){
    const bool eof=fgetc(f_)==EOF&&!ferror(f_);
    uint32_t actual=0;
    if(!closeFile()||!eof||!regular(temp_,actual)||actual!=resumeBytes_){clear();out("TF ERR RESUME CHANGED");return;}
    mode_=Mode::ResumeReady;snprintf(line,sizeof line,"TF PREFIX %lu %08lx",(unsigned long)pos_,(unsigned long)(~c_));out(line);return;
   }
   snprintf(line,sizeof line,"TF VERIFY %lu",(unsigned long)pos_);out(line);return;
  }
  if(!strcmp(op,"CONT")&&count==3&&mode_==Mode::ResumeReady&&number(a[1],n)&&number(a[2],q,16)){
   uint32_t actual=0;
   if(n!=pos_||q!=(~c_)||!absent(final_)||!regular(temp_,actual)||actual!=n){clear();out("TF ERR PREFIX");return;}
   f_=fopen(temp_,"ab");if(!f_){clear();out("TF ERR RESUME APPEND");return;}
   mode_=Mode::Upload;prevPos_=UINT32_MAX;out("TF CONT OK");return;
  }
  if(!strcmp(op,"PUT")&&count==4&&mode_==Mode::None&&pathHex(a[1],rel,false)&&number(a[2],n)&&n<=MaxFile&&number(a[3],q,16)&&full(rel,final_)){
   if(!newTemp()){out("TF ERR CREATE");return;}size_=n;pos_=0;c_=~0u;wanted_=q;mode_=Mode::Upload;prevPos_=UINT32_MAX;seed_+=32;out("TF PUT OK");return;
  }
  if(!strcmp(op,"DATA")&&count==4&&mode_==Mode::Upload&&number(a[1],n)&&number(a[2],q,16)){
   uint8_t data[Chunk];size_t z=0;if(!decode(a[3],data,sizeof data,z)||!z||~crc(~0u,data,z)!=q){out("TF ERR CRC");return;}
   if(n==prevPos_&&z==prevLen_&&q==prevCRC_){snprintf(line,sizeof line,"TF ACK %lu",(unsigned long)pos_);out(line);return;}
   if(n!=pos_||z>size_-pos_){out("TF ERR OFFSET");return;}
   if(fwrite(data,1,z,f_)!=z){clear();out("TF ERR WRITE");return;}
   prevPos_=n;prevLen_=z;prevCRC_=q;c_=crc(c_,data,z);pos_+=z;snprintf(line,sizeof line,"TF ACK %lu",(unsigned long)pos_);out(line);return;
  }
  if(!strcmp(op,"COMMIT")&&count==1&&mode_==Mode::Upload){
   bool good=pos_==size_&&(~c_)==wanted_;
   if(good)good=fflush(f_)==0&&fsync(fileno(f_))==0;
   good=closeFile()&&good;
   if(!good||!beginRead(temp_,Mode::Verify,size_,wanted_)){clear();out("TF ERR SYNC/READBACK");return;}out("TF VERIFY 0");return;
  }
  if(!strcmp(op,"CHECK")&&count==1&&(mode_==Mode::Verify||mode_==Mode::DeleteCheck)){
   auto* b=work_;const size_t z=size_-pos_<sizeof work_?size_-pos_:sizeof work_;
   if(z&&fread(b,1,z,f_)!=z){clear();out("TF ERR READBACK");return;}
   c_=crc(c_,b,z);pos_+=z;if(pos_==size_){finishCheck(out);return;}
   snprintf(line,sizeof line,"TF VERIFY %lu",(unsigned long)pos_);out(line);return;
  }
  if(!strcmp(op,"GET")&&count==2&&mode_==Mode::None&&pathHex(a[1],rel,false)&&full(rel,final_)&&regular(final_,n)){
   if(!beginRead(final_,Mode::Download,n,0)){out("TF ERR OPEN");return;}
   snprintf(line,sizeof line,"TF GET %lu",(unsigned long)n);out(line);return;
  }
  if(!strcmp(op,"READ")&&count==2&&mode_==Mode::Download&&number(a[1],n)&&n<=size_){
   if(n==size_){
    if(pos_!=size_){out("TF ERR OFFSET");return;}
    const bool eof=fgetc(f_)==EOF&&!ferror(f_);uint32_t actual=0;
    if(!closeFile()||!eof||!regular(final_,actual)||actual!=size_){clear();out("TF ERR READ END");return;}
    snprintf(line,sizeof line,"TF END %08lx",(unsigned long)(~c_));out(line);clear();return;
   }
   if(n!=pos_&&n!=prevPos_){out("TF ERR OFFSET");return;}
   uint8_t b[Chunk];size_t z=size_-n<sizeof b?size_-n:sizeof b;
   if(fseek(f_,long(n),SEEK_SET)||fread(b,1,z,f_)!=z){clear();out("TF ERR READ");return;}
   if(n==pos_){c_=crc(c_,b,z);pos_+=z;prevPos_=n;}
   int k=snprintf(line,sizeof line,"TF DATA %lu %08lx ",(unsigned long)n,(unsigned long)(~crc(~0u,b,z)));encode(b,z,line+k);out(line);return;
  }
  if(!strcmp(op,"DEL")&&count==5&&mode_==Mode::None&&!strcmp(a[4],"CONFIRM")&&pathHex(a[1],rel,false)&&number(a[2],n)&&number(a[3],q,16)&&full(rel,final_)){
   if(!beginRead(final_,Mode::DeleteCheck,n,q)){out("TF ERR DELETE OPEN");return;}out("TF VERIFY 0");return;
  }
  if(!strcmp(op,"MKDIR")&&count==2&&mode_==Mode::None&&pathHex(a[1],rel,true)&&strcmp(rel,"/")&&full(rel,path)){
   out(absent(path)&&::mkdir(path,0777)==0?"TF MKDIR OK":"TF ERR MKDIR");return;
  }
  if(!strcmp(op,"RENAME")&&count==4&&mode_==Mode::None&&!strcmp(a[3],"CONFIRM")&&pathHex(a[1],rel,false)&&full(rel,final_)&&pathHex(a[2],rel,false)&&full(rel,path)&&regular(final_,n)){
   out(absent(path)&&::rename(final_,path)==0?"TF RENAME OK":"TF ERR RENAME");return;
  }
  if(!strcmp(op,"LIST")&&count==3&&mode_==Mode::None&&pathHex(a[1],rel,true)&&number(a[2],n)&&n<4096&&full(rel,path)){
   char dir[2*Path+20];snprintf(dir,sizeof dir,"%s",path);
   DIR*d=opendir(dir);if(!d){out("TF ERR LIST");return;}dirent* e=nullptr;unsigned seen=0;bool found=false;
   for(;;){errno=0;e=readdir(d);if(!e)break;
    char candidate[Path+1];int k=snprintf(candidate,sizeof candidate,"%s%s%s",rel,strcmp(rel,"/")?"/":"",e->d_name);
    if(k<=0||k>=int(sizeof candidate)||!full(candidate,path))continue;
    struct stat st{};if(::stat(path,&st))continue;bool isdir=S_ISDIR(st.st_mode);
    if(!safe(candidate,isdir)||(!isdir&&(!S_ISREG(st.st_mode)||st.st_size<0||uint64_t(st.st_size)>MaxFile)))continue;
    if(seen++!=n)continue;
    int x=snprintf(line,sizeof line,"TF ENTRY %c %lu ",isdir?'D':'F',(unsigned long)(isdir?0:st.st_size));
    encode((const uint8_t*)candidate,strlen(candidate),line+x);out(line);found=true;break;
   }
   const int err=errno;closedir(d);if(!found)out(err?"TF ERR LIST":"TF LIST END");return;
  }
  out("TF ERR SYNTAX/STATE");
 }
};
}
