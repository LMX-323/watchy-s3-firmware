#pragma once
#include <cassert>
struct FakeFat {bool begin(bool,const char*,int,const char*){assert(false);return false;}void end(){}};
inline FakeFat FFat;
