#include <cassert>
#include <cstdio>
// Host-only configuration and injected card API. Not real hardware values.
#define WATCHY_BAT_TF_VERIFIED 1
#define WATCHY_BAT_TF_BYTES 1000000ULL
#define WATCHY_BAT_FILE_MOUNT "/tmp/watchy-tf-host-test"
#include "battery_file.hpp"
using namespace lab::batpersist;
int main(){mkdir(WATCHY_BAT_FILE_MOUNT,0700);char p[128];snprintf(p,sizeof p,"%s/BAT1800000000.BIN",WATCHY_BAT_FILE_MOUNT);unlink(p);uint32_t value=1;
 {FileIO io;assert(FileIO::verified());assert(!io.openFile(1800000000,true));assert(access(p,F_OK)!=0);}
 SD_MMC.card=true;SD_MMC.bytes=999999;{FileIO io;assert(!io.openFile(1800000000,true));assert(access(p,F_OK)!=0);}
 SD_MMC.bytes=1000000;{FileIO io;assert(io.openFile(1800000000,true));Log<FileIO> l(io);assert(l.scan()==Scan::Blank);assert(l.append(Kind::Begin,&value,4));SD_MMC.card=false;assert(!l.append(Kind::Sample,&value,4));assert(!io.sync());}
 SD_MMC.card=true;{FileIO io;assert(!io.openFile(1800000000,true));}
 {FileIO io;assert(io.openFile(1800000000,false));Log<FileIO> l(io);assert(l.scan()==Scan::Ready&&l.count()==1);}
 unlink(p);rmdir(WATCHY_BAT_FILE_MOUNT);puts("PASS absent and wrong-card rejection, no format, exclusive creation, removal failure and valid-prefix recovery");}
