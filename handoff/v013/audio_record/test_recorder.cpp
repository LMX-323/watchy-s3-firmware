#include "recorder.hpp"
#include <cassert>
#include <vector>
#include <algorithm>
using namespace watchy_audio;
struct Fake {
 bool open=true,mic=true,off=true,closed=true,unmounted=true,synced=true,p=false,published=false,again=false,error=false,shortWrite=false;
 unsigned writes=0,stops=0;size_t pos=0;std::vector<uint8_t> data;
 bool openNew(uint32_t n){assert(n==MaxBytes+44);if(open)p=true;return open;}
 int write(const uint8_t* b,size_t n){++writes;if(shortWrite)return int(n)-2;if(data.size()<pos+n)data.resize(pos+n);std::copy(b,b+n,data.begin()+pos);pos+=n;return int(n);}
 bool sync(){return synced;}
 bool seek(uint32_t n){pos=n;return true;}
 bool close(){return closed;}
 bool commit(){published=true;p=false;return true;}
 bool unmount(){return unmounted;}
 bool pending(){return p;}
 bool startMic(){return mic;}
 bool stopMic(){++stops;return off;}
 Read read(uint8_t* b,size_t cap,size_t& n){if(error)return Read::Error;if(again)return Read::Again;n=cap;std::fill(b,b+n,0);return Read::Data;}
};
int main(){
 {Lease l;Fake f;Recorder<Fake> r(f,l);
 assert(!r.start(0,false,true,true,true));assert(f.writes==0);
 assert(!r.start(0,true,false,true,true));assert(!r.start(0,true,true,false,true));
 assert(l.acquire(Owner::Music));assert(!r.start(0,true,true,true,true));assert(l.release(Owner::Music));
 assert(r.start(0,true,true,true,true));for(int i=1;i<=8;i++)r.tick(i*16,true);r.stop();
 assert(f.published&&r.status().state==State::Complete&&r.status().bytes==4096&&f.data.size()==4140&&f.data[0]=='R'&&f.data[40]==0&&f.data[41]==16);
 assert(l.owner()==Owner::None&&f.stops==1);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);assert(r.start(0,true,true,true,true));f.shortWrite=true;r.tick(10,true);assert(!f.published&&r.status().partial&&f.stops==1);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);assert(r.start(0,true,true,true,true));f.again=true;r.tick(1001,true);assert(r.status().end==End::Timeout&&!f.published);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);assert(r.start(0,true,true,true,true));f.off=false;r.tick(1,true);r.stop();assert(r.status().stopUnverified&&!f.published&&r.inhibitsSleep());assert(!l.acquire(Owner::Music));}
 {Lease l;Fake f;Recorder<Fake> r(f,l);assert(r.start(0,true,true,true,true));r.tick(1,true);r.tick(30000,true);assert(f.published&&r.status().end==End::Completed);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);f.open=false;assert(!r.start(0,true,true,true,true));assert(f.stops==0&&!f.published);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);f.mic=false;assert(!r.start(0,true,true,true,true));assert(f.stops==1&&!f.published);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);assert(r.start(0,true,true,true,true));r.tick(10,false);assert(!f.published&&f.stops==1);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);assert(r.start(0,true,true,true,true));r.tick(10,true);f.closed=false;r.stop();assert(!f.published&&r.status().partial);}
 {Lease l;Fake f;Recorder<Fake> r(f,l);assert(r.start(0,true,true,true,true));f.error=true;r.tick(10,true);assert(!f.published&&r.status().partial);}
}
