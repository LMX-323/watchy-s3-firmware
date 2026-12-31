#include "battery_trend.hpp"
#include "battery_tf_probe.hpp"
#include "battery_tf_test.hpp"
#include <cassert>
#include <cstdio>
#include <array>
using namespace lab;
struct Raw{bool card=true;unsigned reads=0,writes=0,endcalls=0;uint8_t boot[512]{};uint32_t time(){return 1;}int begin(){return card?0:-1;}int identify(uint64_t&b,const char*&t){b=1048576;t="SD";return 0;}int read(uint32_t,uint8_t*p){++reads;memcpy(p,boot,512);return 0;}int end(){++endcalls;return 0;}};
struct IO {std::array<uint8_t,batpersist::Bytes> data{};bool fail=false;bool write(size_t p,const uint8_t*b,size_t n){if(fail)return false;memcpy(data.data()+p,b,n);return true;}bool read(size_t p,uint8_t*b,size_t n){if(fail)return false;memcpy(b,data.data()+p,n);return true;}bool sync(){return !fail;}};
int main(){Raw r;r.boot[510]=0x55;r.boot[511]=0xaa;memcpy(r.boot+3,"EXFAT   ",8);r.boot[108]=9;r.boot[72]=10;auto p=batprobe::probe(r);assert(p.card&&p.bytes==1048576&&!strcmp(p.fs.type,"exFAT-candidate")&&p.fs.total==5120&&r.reads==1&&r.writes==0&&r.endcalls==1);r.card=false;auto z=batprobe::probe(r);assert(!z.card&&z.error&&r.reads==1);
 IO io;uint32_t crc;assert(battest::write(io,42,crc)&&battest::verify(io,42,crc));io.data[77]^=1;assert(!battest::verify(io,42,crc));io.fail=true;assert(!battest::write(io,42,crc));
 battrend::Session s{};s.epoch=s.last=1800000000;s.minutes=1;s.nonce=1;s.nonce2=2;s.checksum=battrend::seal(s);assert(battrend::valid(s)&&battrend::due(s,s.epoch+20));assert(!battrend::expired(s,s.epoch+119,119));assert(battrend::expired(s,s.epoch+120,120));assert(battrend::capacity(1)==16&&battrend::capacity(5)==4&&battrend::capacity(10)==2&&battrend::capacity(15)==2);
 batlog::Sample obs{3134,3134,3134,4095,4095,4095,1,uint8_t(batlog::RawValid|batlog::RailSuspect),0};uint8_t row[40];battrend::row(row,s,s.epoch+20,obs,7,0,0,false);assert(row[37]==1&&row[12]==255&&row[13]==15&&row[18]==62&&row[19]==12&&row[24]==0&&row[25]==0);
 obs.rawMin=obs.rawMedian=obs.rawMax=3200;obs.mvMin=obs.mvMedian=obs.mvMax=2750;obs.flags=batlog::RawValid|batlog::MvValid;battrend::row(row,s,s.epoch+80,obs,8,60,0,false);assert(row[37]==0);
 s.rows=1;s.last=s.epoch+20;assert(!battrend::observeUsb(s,false));s.wakeWall=s.epoch+30;s.seq=7;s.budget=30;s.checksum=battrend::seal(s);assert(battrend::recover(s,true,7,s.wakeWall+60));assert(!battrend::recover(s,false,7,s.wakeWall+60));assert(battrend::observeUsb(s,true));assert(!battrend::recover(s,true,8,s.wakeWall+60));assert(battrend::expired(s,s.epoch+900,0));assert(!battrend::clockOK(s.epoch,s.epoch,20));puts("PASS sector-only probe, 128KiB byte/CRC verification, saturated sample preservation, unsaturation, deep recovery and bounded duration");}

