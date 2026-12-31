#pragma once
#include <stdint.h>
#include <cassert>
enum {CARD_NONE=0,CARD_SD=1};
struct FakeSD {bool card=false,mounted=false;uint64_t bytes=0;bool setPins(int a,int b,int c){assert(a==4&&b==3&&c==5);return true;}bool begin(const char*,bool one,bool format){assert(one&&!format);return mounted=card;}void end(){mounted=false;}int cardType(){return card?CARD_SD:CARD_NONE;}uint64_t cardSize(){return bytes;}};
inline FakeSD SD_MMC;
