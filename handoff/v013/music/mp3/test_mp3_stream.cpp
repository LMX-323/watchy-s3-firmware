#include "mp3_stream.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

struct Buffer {
 std::vector<uint8_t> bytes;std::size_t cursor=0,totalReads=0;bool fault=false;
 std::size_t size()const{return bytes.size();}
 std::size_t position()const{return cursor;}
 bool seek(uint32_t p){if(p>bytes.size())return false;cursor=p;return true;}
 std::size_t read(uint8_t* p,std::size_t n){
  if(fault)return 0;
  n=std::min(n,bytes.size()-cursor);
  std::memcpy(p,bytes.data()+cursor,n);cursor+=n;totalReads+=n;return n;
 }
};
// Generate elementary MPEG Layer III silent frames; no downloaded music,
// no audio files in the repo. All-zero side information/reservoir/main data.
static Buffer silence(unsigned rate,unsigned channels,unsigned frames){
 Buffer b;
 const bool mpeg1=rate>=32000;
 const unsigned rateIndex=(rate==44100||rate==22050||rate==11025)?0:
   (rate==48000||rate==24000||rate==12000)?1:2;
 const unsigned bitrate=mpeg1?128000:64000;
 const unsigned frameBytes=(mpeg1?144u:72u)*bitrate/rate;
 for(unsigned i=0;i<frames;++i){
  const std::size_t pos=b.bytes.size();
  b.bytes.resize(pos+frameBytes,0);
  b.bytes[pos]=0xff;
  b.bytes[pos+1]=mpeg1?0xfb:rate>=16000?0xf3:0xe3;
  b.bytes[pos+2]=uint8_t((mpeg1?9:8)<<4|(rateIndex<<2));
  b.bytes[pos+3]=channels==1?0xc0:0;
 }
 return b;
}
using Stream=watchy_music::Mp3Stream<Buffer>;
int main(){
 int16_t output[1024]{};
 for(unsigned rate:{8000u,11025u,12000u,16000u,22050u,24000u,32000u,44100u,48000u}){
  for(unsigned channels:{1u,2u}){
   auto file=silence(rate,channels,12);
   Stream s;assert(s.open(file));assert(s.sourceRate()==rate&&s.sourceChannels()==channels);
   uint64_t total=0;int n;
   // Vary output chunk boundaries so interpolation state crosses calls.
   unsigned calls=0;
   do{
    n=s.readStereo(output,1+(calls*137)%512);
    assert(n>=0&&n<=512);++calls;
    for(int j=0;j<n*2;++j)assert(output[j]==0);
    total+=unsigned(n);assert(calls<2000);
   }while(n>0);
   const auto native=uint64_t(12)*(rate>=32000?1152:576);
   const auto wanted=(native*44100+rate-1)/rate;
   if(total!=wanted)std::printf("rate %u channels %u: %llu want %llu\n",rate,channels,
     (unsigned long long)total,(unsigned long long)wanted);
   assert(total==wanted);assert(s.readStereo(output,128)==0);
   s.close();s.close();assert(!s.sourceRate());
  }
 }
 // Invalid long data must not trigger whole-file scan or unbounded allocation.
 Buffer bad;bad.bytes.resize(2u*1024u*1024u,0x55);
 Stream s;assert(!s.open(bad));assert(bad.totalReads<=Stream::kMaxOpenBudget);
 // Malformed ID3 tag should not cause an out-of-file seek or allocation.
 Buffer tag;tag.bytes={ 'I','D','3',4,0,0,0x7f,0x7f,0x7f,0x7f,0,0,0,0,0,0 };
 assert(!s.open(tag));
 // Card starts to fail after open: the next refill must stop, not pretend EOF.
 auto dropped=silence(44100,2,120);assert(s.open(dropped));
 dropped.fault=true;int rc=0;
 for(unsigned i=0;i<1000;++i){rc=s.readStereo(output,512);if(rc<=0)break;}
 assert(rc==-1);s.close();
 // Reject an impossible output request; still reusable for another file.
 auto valid=silence(44100,2,8);assert(s.open(valid));assert(s.readStereo(output,513)==-1);
 s.close();assert(s.open(valid));assert(s.readStereo(output,1)==1);
 std::printf("PASS 18 rate/channel combinations, resampled duration, silence, bounded invalid input and real I/O failure; decoder state %u B, wrapper %u B\n",
   unsigned(sizeof(drmp3)),unsigned(sizeof(Stream)));
}
