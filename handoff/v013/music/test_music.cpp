#include "music_core.hpp"
#include <vector>
#include <cassert>
#include <iostream>
using namespace watchy_music;
struct Read{
 std::vector<uint8_t> bytes;size_t p=0;
 size_t size(){return bytes.size();}bool seek(size_t x){if(x>bytes.size())return false;p=x;return true;}
 size_t read(uint8_t*b,size_t n){if(n>bytes.size()-p)return 0;memcpy(b,bytes.data()+p,n);p+=n;return n;}
};
void four(Read&r,const char*s){for(int i=0;i<4;i++)r.bytes.push_back(s[i]);}
void put16(Read&r,uint16_t v){r.bytes.push_back(v);r.bytes.push_back(v>>8);}
void put32(Read&r,uint32_t v){put16(r,v);put16(r,v>>16);}
Read wave(unsigned channels=1,bool junk=false){Read r;four(r,"RIFF");put32(r,0);four(r,"WAVE");
 if(junk){four(r,"JUNK");put32(r,1);put16(r,0);}
 four(r,"fmt ");put32(r,16);put16(r,1);put16(r,channels);put32(r,44100);put32(r,44100*channels*2);put16(r,channels*2);put16(r,16);
 four(r,"data");put32(r,4);put16(r,0);put16(r,0);r.bytes[4]=uint8_t(r.size()-8);return r;}
int main(){Wav w;auto a=wave();assert(parseWav(a,w)&&w.channels==1&&w.offset==44&&w.length==4);
 auto b=wave(2,true);assert(parseWav(b,w)&&w.channels==2&&w.offset==54);
 auto bad=wave();bad.bytes.pop_back();assert(!parseWav(bad,w));
 bad=wave();bad.bytes[24]=0;assert(!parseWav(bad,w));
 bad=wave();bad.bytes[40]=0xff;assert(!parseWav(bad,w));
 bad=wave();bad.bytes[20]=3;assert(!parseWav(bad,w));
 assert(trackName("a 01.wav")&&!trackName("../a.wav")&&!trackName("foo/bar.wav")&&trackName("a.mp3")&&trackName("A.WAV")&&!trackName(".x.wav"));
 assert(label("Hello")&&label(u8"测试")&&!label("bad\n")&&!label("\xc0\x80")&&!label("\xed\xa0\x80"));
 uint8_t raw[]={0xff,0x7f,0,0x80};int16_t dst[4];stereo(raw,1,2,dst);assert(dst[0]==32767/12&&dst[1]==-32768/12);stereo(raw,2,1,dst);assert(dst[0]==dst[1]&&dst[2]==dst[3]);
 std::cout<<"music core tests passed\n";
}
