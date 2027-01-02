#include <cassert>
#include <cstdio>
#include <cstring>
#include "step_runtime.hpp"
uint32_t mockMs=1000;MockWire Wire;
struct FakeBus{
 uint8_t reg[256]{},feature[38]{};
 unsigned uploads=0,writes=0,reads=0,resets=0;uint16_t ptr=0;uint32_t count=0;bool fail=false,badUpload=false;
 FakeBus(){reg[0]=0x12;reg[3]=0x80;reg[0x7c]=3;reg[0x40]=0xa8;reg[0x41]=1;feature[0x22]=0xcd;feature[0x23]=4;}
 bool begin(){return true;}
 bool read(uint8_t a,uint8_t r,uint8_t*b,size_t n){
  ++reads;if(a!=0x19||fail||n>24)return false;
  if(r==0x5e){if(ptr<0x100||size_t((ptr-0x100)*2)+n>38)return false;memcpy(b,feature+(ptr-0x100)*2,n);return true;}
  if(r==0x1e&&n==4){for(unsigned i=0;i<4;i++)b[i]=uint8_t(count>>(8*i));return true;}
  if(r==0x12&&n==6){memset(b,0,6);b[5]=0x40;return true;} // +1g Z at native +/-2g
  memcpy(b,reg+r,n);return true;
 }
 bool write(uint8_t a,uint8_t r,const uint8_t*b,size_t n){
  ++writes;if(a!=0x19||fail||n>24)return false;
  if(r==0x5e){
   if(!reg[0x59]){if(badUpload)return false;uploads+=n;return true;}
   if(ptr<0x100||size_t((ptr-0x100)*2)+n>38)return false;
   memcpy(feature+(ptr-0x100)*2,b,n);return true;
  }
  if(r==0x7e&&b[0]==0xb6){resets++;reg[0x2a]=reg[0x59]=reg[0x7d]=0;reg[0x7c]=3;reg[0x40]=0xa8;reg[0x41]=0;count=0;feature[0xb]=0;uploads=0;return true;}
  memcpy(reg+r,b,n);
  if(r==0x5b||r==0x5c)ptr=(reg[0x5b]&15)|(uint16_t(reg[0x5c])<<4);
  if(r==0x59&&b[0]==1){reg[0x2a]=uploads==6144;reg[0x5b]=0;reg[0x5c]=0x10;ptr=0x100;}
  return true;
 }
 bool write(uint8_t a,uint8_t r,uint8_t b){return write(a,r,&b,1);}
};
using Runtime=lab::NativeDailyStepRuntime<FakeBus>;
using lab::native422::Journal;
using lab::StepJournal;
static constexpr uint64_t day=1798848000ULL; // 2027-01-02 midnight UTC+8, test uses computed boundary below
static uint64_t midnight(uint64_t t){return ((t+8u*3600u)/86400u)*86400u-8u*3600u;}
static void start(Runtime&r,Journal&j,uint64_t t){
 r.bindNativeJournal(j);assert(r.recoverPower(true));r.restore({},true,t);
 r.setNativePower(true,false,t);r.tick(t,mockMs);assert(r.nativeActive()&&!r.awakeRequired()&&r.preSleep()&&r.known());
}
int main(){
 uint64_t t=midnight(day)+3600;
 FakeBus b;Journal j{};lab::StepPowerJournal old{};Runtime r(b,&old);start(r,j,t);
 assert(b.uploads==6144&&b.reg[0x7d]==4&&b.reg[0x40]==0xa8&&b.reg[0x41]==0&&(b.feature[11]&16));
 assert(lab::native422::valid(j)&&r.count()==0&&r.view().partialOnly);
 const unsigned initialReads=b.reads;for(unsigned i=0;i<50;++i)r.tick(t+1,mockMs++);
 assert(b.reads==initialReads); // no awake sample polling
 b.count=0;r.setNativePower(true,false,t+600);r.tick(t+600,mockMs);assert(r.count()==0);
 // ESP resets into minute wake with exact sensor and RTC memory retained.
 const auto before=b.resets;Runtime deep(b,&old);deep.bindNativeJournal(j);assert(deep.recoverPower(true));deep.restore({},true,t+720);
 b.count=110;deep.setNativePower(true,false,t+720);deep.tick(t+720,mockMs);
 assert(deep.nativeActive()&&deep.count()==110&&b.resets==before&&b.uploads==6144&&!deep.awakeRequired());
 // A real PPG borrower uses XYZ without reprogramming or stopping the sensor.
 const unsigned w=b.writes;assert(deep.motionStart()&&deep.awakeRequired()&&!deep.preSleep());int16_t x,y,z;uint32_t at;
 mockMs+=30;assert(deep.motionRead(x,y,z,at)&&x==0&&y==0&&z==1000);assert(deep.motionStop()&&!deep.awakeRequired());
 assert(b.writes==w&&deep.nativeActive()&&deep.preSleep());
 b.count=217;deep.setNativePower(true,false,t+780);deep.tick(t+780,mockMs);assert(deep.count()==217);
 // Logical midnight baseline without resetting BMA; ambiguous gap omitted.
 const uint64_t end=midnight(t)+86400;
 deep.setNativePower(true,false,end-60);deep.tick(end-60,mockMs);b.count=219;
 deep.setNativePower(true,false,end);deep.tick(end,mockMs);assert(deep.count()==0&&deep.nativeActive()&&b.resets==before&&!deep.view().partialOnly);
 b.count=225;deep.setNativePower(true,false,end+60);deep.tick(end+60,mockMs);assert(deep.count()==6);
 // Known empty stops hardware and verifies exact original state; no raw software fallback.
 deep.setNativePower(false,true,end+61);deep.tick(end+61,mockMs);
 assert(!deep.nativeActive()&&deep.preSleep()&&b.reg[0x2a]==0&&b.reg[0x7d]==0&&b.reg[0x7c]==3&&b.reg[0x41]==1);
 deep.setNativePower(true,false,end+120);deep.tick(end+120,mockMs);assert(deep.nativeActive()&&deep.count()==6&&deep.view().partialOnly);
 // Time rollback does not manufacture counts; same day preserves credited total.
 b.count=66;deep.setNativePower(true,false,end+60);deep.tick(end+60,mockMs);assert(deep.count()==6&&deep.view().partialOnly);
 assert(deep.configureNative(false,end+60)&&!deep.nativeActive()&&!deep.nativeEnabled()&&lab::native422::valid(j));
 // Wrong ID and upload fault cannot reach a counting state.
 {FakeBus d;d.reg[0]=0x13;Journal q{};Runtime n(d);n.bindNativeJournal(q);assert(n.recoverPower(true));n.restore({},true,t);n.setNativePower(true,false,t);n.tick(t,mockMs);assert(!n.nativeActive()&&!d.uploads&&!d.writes);}
 {FakeBus d;d.badUpload=true;Journal q{};Runtime n(d);n.bindNativeJournal(q);assert(n.recoverPower(true));n.restore({},true,t);n.setNativePower(true,false,t);n.tick(t,mockMs);assert(!n.nativeActive()&&n.failed()&&d.reg[0x7d]==0&&d.resets==1);}
 {FakeBus d;Journal q{};Runtime n(d);start(n,q,t);const auto reset=d.resets;d.fail=true;Runtime w(d);w.bindNativeJournal(q);assert(!w.recoverPower(true)&&w.unsafe()&&!w.preSleep());d.fail=false;Runtime recover(d);recover.bindNativeJournal(q);assert(recover.recoverPower(true)&&d.resets==reset);}
 // Unknown power is tolerated only across ordinary cache refresh, not indefinitely.
 {FakeBus d;Journal q{};Runtime n(d);start(n,q,t);n.setNativePower(false,false,t+60);n.tick(t+60,mockMs);assert(n.nativeActive());n.setNativePower(false,false,t+301);n.tick(t+301,mockMs);assert(!n.nativeActive()&&d.reg[0x7d]==0&&n.preSleep());}
 // Pure baseline rules: wrap, reset discontinuity, implausible jump, invalid date.
 {uint32_t d=0;assert(lab::native422::deltaFor(0xfffffff0,5,60,d)&&d==21);assert(!lab::native422::deltaFor(500,0,60,d));assert(!lab::native422::deltaFor(0,1000,60,d));}
 puts("PASS native422 start/1-min idle/deep retained count/PPG shared XYZ/midnight logical reset/low power/clock rollback/config failure/wrap");
}
