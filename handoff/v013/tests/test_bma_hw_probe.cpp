#include "bma_hw_probe.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using lab::bmahwd::State;
using lab::bmahwd::inspect;
struct Bus {
 uint8_t data[256]{};
 unsigned calls=0,reads=0,counterReads=0;
 uint8_t address=0x18;
 bool beginOK=true,dual=false,ambiguous=false,dropSecond=false,changeInit=false,changePower=false;
 bool failRaw=false,stepForward=false,stepReset=false,stepJump=false;
 Bus(){data[0]=0x12;data[0x2a]=1;data[0x7c]=3;data[0x7d]=4;data[0x40]=0x27;data[0x41]=1;
 data[0x18]=0x12;data[0x19]=0x34;data[0x1a]=0x56;data[0x1e]=0x78;data[0x1f]=0x56;data[0x20]=0x34;data[0x21]=0x12;}
 bool begin(){++calls;return beginOK;}
 bool read(uint8_t a,uint8_t r,uint8_t* b,size_t n){
 ++reads;
 assert(a==0x18||a==0x19);
 if(a!=address&&!dual)return false;
 assert(r==0||r==0x2a||r==0x7c||r==0x40||r==0x18||r==0x1e);
 if(r==0&&dropSecond&&reads==2)return false;
 if(r==0&&ambiguous&&reads==2){*b=0x13;return true;}
 if(r==0x1e){
  ++counterReads;assert(data[0x2a]==1&&n==4);
  if(failRaw)return false;
 }
 memcpy(b,data+r,n);
 if(r==0x2a&&changeInit&&counterReads>=2)*b=0;
 if(r==0x7c&&changePower&&counterReads>=2)b[1]=0;
 if(r==0x1e&&counterReads==2){if(stepForward)b[0]++;if(stepReset)b[0]--;if(stepJump)b[0]+=9;}
 return true;
 }
 // Deliberately no write method: compilation proves inspect cannot write.
};
int main(){
 {Bus b;auto s=inspect(b,false);assert(s.state==State::Busy&&!b.calls&&!b.reads);}
 {Bus b;b.beginOK=false;auto s=inspect(b,true);assert(s.state==State::IoError&&!b.reads);}
 {Bus b;b.data[0]=0x13;auto s=inspect(b,true);assert(s.state==State::NoMatch&&!b.counterReads&&!s.rawObserved);}
 {Bus b;b.dual=true;auto s=inspect(b,true);assert(s.state==State::Ambiguous&&!b.counterReads);}
 {Bus b;b.ambiguous=true;assert(inspect(b,true).state==State::Ambiguous&&!b.counterReads);}
 {Bus b;b.dropSecond=true;assert(inspect(b,true).state==State::Ambiguous&&!b.counterReads);}
 for(uint8_t val:{uint8_t(0),uint8_t(2),uint8_t(0x81),uint8_t(0xff)}){
  Bus b;b.data[0x2a]=val;auto s=inspect(b,true);assert(s.state==State::Uninitialized&&s.snapshotObserved&&!s.rawObserved&&!b.counterReads);
 }
 for(uint8_t address:{uint8_t(0x18),uint8_t(0x19)}){
  Bus b;b.address=address;b.stepForward=true;auto s=inspect(b,true);assert(s.state==State::InitializedRaw&&s.snapshotObserved&&s.rawObserved);
  assert(s.address==address&&s.id==0x12&&s.sensorTime==0x563412&&s.rawFirst==0x12345678&&s.rawSecond==0x12345679&&b.counterReads==2&&b.reads<=16);
 }
 for(int kind=0;kind<5;++kind){Bus b;
  if(kind==0)b.failRaw=true;else if(kind==1)b.changeInit=true;else if(kind==2)b.changePower=true;else if(kind==3)b.stepReset=true;else b.stepJump=true;
  auto s=inspect(b,true);assert(s.state==(kind==0?State::IoError:State::Changed)&&!s.rawObserved&&s.rawFirst==0&&s.rawSecond==0);
 }
 puts("PASS BMA HW inspect: read-only bus (no write API), idle/ID ambiguity, exact initialized state gate, raw little-endian non-credit, change/reset/read-fault rejection, bounded read count");
}
