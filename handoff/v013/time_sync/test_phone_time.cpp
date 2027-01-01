#include "phone_time.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace lab;
int main(){
 uint8_t c[]={0xeb,0x07,1,1,10,0,0,5,0,0}; // 2027-01-01 Friday
 uint8_t z[]={32,0};int offset=0;uint64_t t=0,out=0;
 assert(ctsOffset(z,2,offset)&&offset==480);
 assert(ctsUtc(c,10,offset,t)&&t==1798768800ull);
 assert(phoneCorrection({t,100},300,0,true,out)==PhoneCorrection::Set&&out==t);
 assert(phoneCorrection({t,100},3100,t+3,true,out)==PhoneCorrection::AlreadyClose);
 assert(phoneCorrection({t,100},4100,t-4,true,out)==PhoneCorrection::Set&&out==t+4);
 assert(phoneCorrection({t,0xfffffff0},19,t-6,true,out)==PhoneCorrection::Set&&out==t);
 assert(phoneCorrection({t,100},5101,t,true,out)==PhoneCorrection::Reject);
 assert(phoneCorrection({t,100},200,t,false,out)==PhoneCorrection::Reject);
 assert(phoneCorrection({t,100},200,t+86401,true,out)==PhoneCorrection::Reject);
 assert(phoneCorrection({t,100},200,t-86401,true,out)==PhoneCorrection::Reject);
 z[0]=uint8_t(-20);z[1]=4;assert(ctsOffset(z,2,offset)&&offset==-240);
 uint8_t dst[]={0xeb,0x07,3,14,3,0,0,7,0,0};
 assert(ctsUtc(dst,10,offset,t)&&t==1805007600ull);
 z[0]=0x80;assert(!ctsOffset(z,2,offset));z[0]=32;z[1]=0xff;assert(!ctsOffset(z,2,offset));z[1]=1;assert(!ctsOffset(z,2,offset));
 assert(!ctsOffset(z,1,offset));assert(!ctsUtc(c,9,480,t));
 c[7]=6;assert(!ctsUtc(c,10,480,t));c[7]=0;assert(ctsUtc(c,10,480,t));
 c[2]=2;c[3]=29;assert(!ctsUtc(c,10,480,t));c[0]=0xec;c[4]=20;assert(ctsUtc(c,10,480,t)&&t==1835438400ull);
 c[4]=24;assert(!ctsUtc(c,10,480,t));c[4]=20;c[6]=60;assert(!ctsUtc(c,10,480,t));
 std::puts("PASS CTS UTC/DST/weekday/leap/unknown/length/range, fresh wrap-safe correction, large jump and busy reject");
}
