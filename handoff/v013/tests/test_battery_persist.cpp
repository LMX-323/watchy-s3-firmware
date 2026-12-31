#include "battery_persist.hpp"
#include <array>
#include <cassert>
#include <cstdio>
using namespace lab::batpersist;
struct IO {std::array<uint8_t,Bytes> data;int fail=-1,calls=0;IO(){data.fill(0xff);}bool read(size_t p,uint8_t*b,size_t n){memcpy(b,data.data()+p,n);return true;}bool write(size_t p,const uint8_t*b,size_t n){if(calls++==fail){memcpy(data.data()+p,b,n/2);return false;}memcpy(data.data()+p,b,n);return true;}bool sync(){return calls++!=fail;}};
int main(){uint32_t row=123;IO io;Log<IO> l(io);assert(l.scan()==Scan::Blank);assert(l.append(Kind::Begin,&row,4));assert(l.append(Kind::Sample,&row,4));Log<IO> recovered(io);assert(recovered.scan()==Scan::Ready&&recovered.count()==2);assert(recovered.append(Kind::End,&row,4));assert(l.scan()==Scan::Closed);assert(!l.append(Kind::Sample,&row,4));for(int f=0;f<4;++f){IO x;Log<IO> p(x);p.scan();assert(p.append(Kind::Begin,&row,4));x.fail=x.calls+f;assert(!p.append(Kind::Sample,&row,4));Log<IO> q(x);auto s=q.scan();assert(s==Scan::Torn||s==Scan::Ready);assert(q.count()>=1);if(s==Scan::Torn)assert(!q.append(Kind::Sample,&row,4));}io.data[Slot+15]^=1;assert(l.scan()==Scan::Torn&&l.count()==1);puts("PASS persistent journal commit, CRC, valid-prefix recovery, interruption, no overwrite");}
