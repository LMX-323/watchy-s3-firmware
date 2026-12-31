#include <cassert>
#include <cstdio>
#define WATCHY_BAT_TF_TEST_ALLOWED 1
#define WATCHY_BAT_FILE_MOUNT "/tmp/watchy-tf-auth-test"
#include "battery_file.hpp"
#include "battery_tf_test.hpp"
using namespace lab;
int main(){mkdir(WATCHY_BAT_FILE_MOUNT,0700);const char*test=WATCHY_BAT_FILE_MOUNT "/TST1800000000.BIN";const char*trend=WATCHY_BAT_FILE_MOUNT "/TRD1800000000.BIN";unlink(test);unlink(trend);SD_MMC.card=true;SD_MMC.bytes=1000000;assert(!batpersist::FileIO::verified());
 {batpersist::FileIO f;assert(!f.openFile(1800000000,true,batpersist::FileKind::Test));assert(access(test,F_OK)!=0);}
 {batpersist::FileIO f;assert(!f.openFile(1800000000,true,batpersist::FileKind::Trend,false,1000000));assert(access(trend,F_OK)!=0);}
 uint32_t crc=0;{batpersist::FileIO f;assert(f.openFile(1800000000,true,batpersist::FileKind::Test,false,1000000));assert(battest::write(f,42,crc));}
 {batpersist::FileIO f;assert(!f.openFile(1800000000,true,batpersist::FileKind::Test,false,1000000));}
 {batpersist::FileIO f;assert(f.openFile(1800000000,false,batpersist::FileKind::Test,true,1000000));assert(battest::verify(f,42,crc));}
 unlink(test);rmdir(WATCHY_BAT_FILE_MOUNT);puts("PASS test-only gate with no persistence proof, missing authorization/capacity fails, trend remains locked, exclusive test and readback");}
