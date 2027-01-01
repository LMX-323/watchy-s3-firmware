#pragma once
#include "ppg_capture.hpp"
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace lab { namespace ppgbatch {
static constexpr size_t BufferBytes=26000;
inline uint32_t crc32(const uint8_t*p,size_t n){uint32_t v=0xffffffffu;while(n--){v^=*p++;for(unsigned i=0;i<8;++i)v=(v>>1)^((v&1)?0xedb88320u:0);}return ~v;}
class Writer{
 uint8_t*p_;size_t cap_,n_=0;bool ok_=true;
public:
 Writer(uint8_t*p,size_t cap):p_(p),cap_(cap){}
 void bytes(const void*p,size_t n){if(!ok_||n>cap_-n_){ok_=false;return;}memcpy(p_+n_,p,n);n_+=n;}
 void u8(uint8_t v){bytes(&v,1);}void u16(uint16_t v){u8(uint8_t(v));u8(uint8_t(v>>8));}
 void u32(uint32_t v){u16(uint16_t(v));u16(uint16_t(v>>16));}void u64(uint64_t v){u32(uint32_t(v));u32(uint32_t(v>>32));}
 size_t done(){if(!ok_||n_+4>cap_)return 0;const auto crc=crc32(p_,n_);u32(crc);return ok_?n_:0;}
};
// No identity or calibrated SpO2. Only captured, verified-shutdown values.
template<class C> size_t encode(const C&cap,uint8_t*out,size_t len,uint32_t id,uint8_t round,uint32_t elapsed,uint64_t utc){
 if(!cap.batchReady()||!id||round<1||round>30)return 0;
 const auto&m=cap.meta();const auto&x=cap.motionMeta();if(m.count>1024||x.count>512)return 0;
 Writer w(out,len);w.bytes("WPPGB01\0",8);w.u32(id);w.u8(round);w.u8(uint8_t(m.label));w.u16(m.elapsedMs);w.u32(elapsed);w.u64(utc);
 w.u16(m.count);w.u16(x.count);w.u16(m.accepted);w.u16(m.longest);w.u16(m.resets);w.u16(m.bpm);w.u16(m.ratio);
 w.u8(m.failure);w.u8(m.quality);w.u8(m.stage);w.u8(m.timing);w.u8(m.settlingRestarts);w.u8((m.quiet?1:0)|(m.truncated?2:0)|(x.truncated?4:0)|(m.shutdownVerified?8:0));
 w.u16(x.missing);w.u16(x.invalidTime);w.u16(x.duplicate);w.u16(x.nonmonotonic);w.u16(x.gaps);w.u16(x.maxGapMs);
 for(unsigned i=0;i<m.count;++i){ppgcap::Row v;if(!cap.batchRow(i,v))return 0;w.u32(v.red);w.u32(v.ir);w.u16(v.pollMs);w.u16(v.segment);w.u16(v.position);w.u8(v.batchIndex);w.u8(v.batchSize);w.u8(v.adc);w.u8(v.flags);}
 for(unsigned i=0;i<x.count;++i){ppgcap::MotionRow v;if(!cap.batchMotionRow(i,v))return 0;w.u16(uint16_t(v.x));w.u16(uint16_t(v.y));w.u16(uint16_t(v.z));w.u16(v.sampleMs);w.u16(v.pollMs);}
 return w.done();
}
}}
