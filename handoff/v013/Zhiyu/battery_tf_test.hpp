#pragma once
#include "battery_persist.hpp"
namespace lab { namespace battest {
// Deterministic per-byte data, plus CRC32 accumulated from the same expected
// pattern. File length is fixed; no user filename scanning or modification.
inline uint8_t pattern(uint32_t seed,size_t offset){uint32_t x=seed^uint32_t(offset)*0x9e3779b9u;x^=x>>16;x*=0x85ebca6bu;x^=x>>13;return uint8_t(x);}
inline uint32_t crcStep(uint32_t c,const uint8_t*p,size_t n){while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return c;}
template<class IO> bool write(IO&io,uint32_t seed,uint32_t&crc){uint8_t b[512];uint32_t c=~0u;for(size_t i=0;i<batpersist::Bytes;i+=sizeof b){for(size_t j=0;j<sizeof b;j++)b[j]=pattern(seed,i+j);c=crcStep(c,b,sizeof b);if(!io.write(i,b,sizeof b))return false;}crc=~c;return io.sync();}
template<class IO> bool verify(IO&io,uint32_t seed,uint32_t expected){uint8_t b[512];uint32_t c=~0u;for(size_t i=0;i<batpersist::Bytes;i+=sizeof b){if(!io.read(i,b,sizeof b))return false;c=crcStep(c,b,sizeof b);for(size_t j=0;j<sizeof b;j++)if(b[j]!=pattern(seed,i+j))return false;}return ~c==expected;}
}}
