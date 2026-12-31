#include <cassert>
#include <cstdio>
#include <cerrno>
#define WATCHY_BAT_TF_VERIFIED 1
#define WATCHY_BAT_TF_BYTES 1000000ULL
#define WATCHY_BAT_FILE_MOUNT "/tmp/watchy-tf-host-test"
#include "battery_file.hpp"
using namespace lab::batpersist;
// The simulated SD OCR/CSD never changes during removal. Inject actual VFS
// failure/short writes and fsync failure using linker wrap, not a fake cardType.
static int failWrite=-1,failRead=-1,failSync=-1;static bool shortWrite=false;
extern "C" ssize_t __real_write(int,const void*,size_t);extern "C" ssize_t __real_read(int,void*,size_t);extern "C" int __real_fsync(int);
extern "C" ssize_t __wrap_write(int fd,const void*p,size_t n){if(failWrite==0){errno=EIO;return shortWrite?__real_write(fd,p,n/2):-1;}if(failWrite>0)--failWrite;return __real_write(fd,p,n);}
extern "C" ssize_t __wrap_read(int fd,void*p,size_t n){if(failRead==0){errno=EIO;return -1;}if(failRead>0)--failRead;return __real_read(fd,p,n);}
extern "C" int __wrap_fsync(int fd){if(failSync==0){errno=EIO;return -1;}if(failSync>0)--failSync;return __real_fsync(fd);}
int main(){mkdir(WATCHY_BAT_FILE_MOUNT,0700);char p[128];snprintf(p,sizeof p,"%s/BAT1800000000.BIN",WATCHY_BAT_FILE_MOUNT);unlink(p);uint32_t value=1;
 {FileIO io;assert(FileIO::verified());assert(!io.openFile(1800000000,true));assert(access(p,F_OK)!=0);}
 SD_MMC.card=true;SD_MMC.bytes=999999;{FileIO io;assert(!io.openFile(1800000000,true));assert(access(p,F_OK)!=0);}
 SD_MMC.bytes=1000000;
 {FileIO io;assert(!io.openFile(1800000000,true,FileKind::Test,false,1000000));}
 // Preallocation removal with unchanged card metadata; incomplete new file is never reused.
 failWrite=4;shortWrite=true;{FileIO io;assert(!io.openFile(1800000000,true));assert(io.present());}failWrite=-1;shortWrite=false;{FileIO io;assert(!io.openFile(1800000000,true));assert(!io.openFile(1800000000,false));}unlink(p);
 failSync=0;{FileIO io;assert(!io.openFile(1800000000,true));}failSync=-1;unlink(p);
 {FileIO io;assert(io.openFile(1800000000,true));Log<FileIO> l(io);assert(l.scan()==Scan::Blank);assert(l.append(Kind::Begin,&value,4));assert(l.matchesBegin(&value,4));uint32_t other=2;assert(!l.matchesBegin(&other,4));
 failRead=0;assert(!l.append(Kind::Sample,&value,4));assert(io.present());failRead=-1;}
 {FileIO io;assert(io.openFile(1800000000,false));Log<FileIO> l(io);assert(l.scan()==Scan::Ready&&l.count()==1);failWrite=0;shortWrite=true;assert(!l.append(Kind::Sample,&value,4));assert(io.present());failWrite=-1;shortWrite=false;}
 {FileIO io;assert(io.openFile(1800000000,false));Log<FileIO> l(io);assert(l.scan()==Scan::Torn&&l.count()==1);assert(!l.append(Kind::Sample,&value,4));}unlink(p);
 {FileIO io;assert(io.openFile(1800000000,true));Log<FileIO> l(io);assert(l.scan()==Scan::Blank);assert(l.append(Kind::Begin,&value,4));failSync=0;assert(!l.append(Kind::Sample,&value,4));assert(io.present());failSync=-1;}
 {FileIO io;assert(io.openFile(1800000000,false));Log<FileIO> l(io);assert(l.scan()==Scan::Torn&&l.count()==1);}unlink(p);rmdir(WATCHY_BAT_FILE_MOUNT);
 puts("PASS cached card metadata remains valid: preallocation short write/fsync, read failure, append short write/fsync, exclusive creation, wrong Begin and valid-prefix recovery");}

