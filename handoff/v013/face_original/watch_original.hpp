#pragma once
#include <stdint.h>
namespace watch_original {
inline bool& enabled(){static bool value=false;return value;}
inline uint8_t& merchant(){static uint8_t value=0;return value;}
inline bool inverted(){return enabled()||merchant()==2||merchant()==7;}
}
