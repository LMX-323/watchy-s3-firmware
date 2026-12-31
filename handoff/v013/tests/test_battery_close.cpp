#include <cassert>
#include <cstdio>
#include <cerrno>
#define WATCHY_BAT_TF_VERIFIED 1
#define WATCHY_BAT_TF_BYTES 1000000ULL
#define WATCHY_BAT_FILE_MOUNT "/tmp/watchy-close-host-test"
#include "battery_file.hpp"
using namespace lab::batpersist;
static bool fail=false;static unsigned closes=0;
extern "C" int __real_close(int);
extern "C" int __wrap_close(int fd){++closes;const int rc=__real_close(fd);if(fail){errno=EIO;return -1;}return rc;}
int main(){mkdir(WATCHY_BAT_FILE_MOUNT,0700);const char*p=WATCHY_BAT_FILE_MOUNT "/BAT1800000000.BIN";unlink(p);SD_MMC.card=true;SD_MMC.bytes=1000000;{
 FileIO io;assert(io.openFile(1800000000,true));fail=true;assert(!io.closeFile());assert(closes==1);fail=false;assert(io.closeFile());assert(closes==1);}
 {FileIO io;assert(io.openFile(1800000000,false,FileKind::Legacy,true));assert(io.closeFile());assert(closes==2);}unlink(p);rmdir(WATCHY_BAT_FILE_MOUNT);puts("PASS explicit POSIX close failure reported; descriptor not closed twice");}
