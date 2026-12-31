#include <cassert>
#include <cstdio>
#define ARDUINO_ARCH_ESP32 1 // target gate without real Arduino/SD hardware
#define WATCHY_BAT_TF_VERIFIED 1
#define WATCHY_BAT_TF_TEST_ALLOWED 1
#define WATCHY_BAT_TF_BYTES 1000000ULL
#include "battery_file.hpp"
int main(){using namespace lab::batpersist;SD_MMC.card=true;SD_MMC.bytes=WATCHY_BAT_TF_BYTES;static_assert(!FileIO::tfLifecycleSafe(),"physical FAT must stay locked");assert(!FileIO::verified());FileIO io;assert(!io.openFile(1800000000,true,FileKind::Test,false,WATCHY_BAT_TF_BYTES));assert(!io.openFile(1800000000,true,FileKind::Trend));assert(!SD_MMC.mounted);puts("PASS target FAT protective lock refuses mount even with old verification flags");}
