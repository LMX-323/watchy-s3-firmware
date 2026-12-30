#include "ppg_runtime.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <cstring>
using lab::ppg::Failure;using watchy::mite::HealthPhase;
namespace{
struct Bus{
 uint8_t reg[256]{};unsigned writes=0;uint32_t n=0;bool contact=true,ambient=false,overflow=false,empty=false,wrongId=false,failRead=false,failStop=false,flat=false,drift=false;
 bool begin(){reg[0xff]=wrongId?0:0x15;return true;}
 bool write(uint8_t a,uint8_t r,uint8_t v){assert(a==0x57);++writes;if(failStop&&r==9&&v==0x83)return false;reg[r]=v;return true;}
 bool read(uint8_t a,uint8_t r,uint8_t*b,size_t size){
  assert(a==0x57);
  if(failRead&&r==0)return false;
  if(r==0&&size==2){b[0]=ambient?0x20:0;b[1]=0;return true;}
  if(r==4&&size==3){b[0]=empty?0:1;b[1]=overflow?1:0;b[2]=0;return true;}
  if(r==7&&size==6){
   assert(reg[9]==3);double t=n++/50.0;double wave=flat?0:std::sin(t*2*3.141592653589793*1.25);
   uint32_t red=contact?uint32_t(70000+1000*wave+(drift?2000*t:0)):100;
   uint32_t ir=contact?uint32_t(90000+2100*wave):100;
   auto put=[&](uint8_t*p,uint32_t x){p[0]=uint8_t(x>>16);p[1]=uint8_t(x>>8);p[2]=uint8_t(x);};put(b,red);put(b+3,ir);return true;
  }
  assert(size==1);*b=reg[r];return true;
 }
 bool off()const{return (reg[9]&0x80)&&reg[0xc]==0&&reg[0xd]==0;}
};
struct Motion{
 uint32_t now=0;bool started=false,moving=false,missing=false,failStart=false,failStop=false;
 bool motionStart(){started=true;return !failStart;}
 bool motionStop(){if(failStop)return false;started=false;return true;}
 bool motionRead(int16_t&x,int16_t&y,int16_t&z,uint32_t&at){if(!started||missing)return false;x=moving?(now/20%2?700:-700):0;y=0;z=1000;at=now;return true;}
};
using Runtime=lab::PpgRuntime<Bus,Motion>;
struct Rig{Bus b;Motion m;lab::PpgRetained retained{};Runtime r{b,m,retained};void run(uint32_t begin,uint32_t end,bool safe=true){for(uint32_t n=begin;n<=end;n+=20){m.now=n;r.poll(n,safe);}}};
void nominal(){Rig x;x.r.recover(0);assert(x.b.writes==0);assert(x.r.start(0,true));assert(x.r.awakeRequired());x.run(20,13000);
 auto v=x.r.view();assert(v.phase==HealthPhase::Result&&v.heartRateValid&&v.bpm>=74&&v.bpm<=76&&v.sampleFresh&&!v.spo2Valid);
 assert(x.r.ratioMilli()>550&&x.r.ratioMilli()<700&&x.b.off()&&!x.m.started&&!x.r.awakeRequired()&&x.retained.armed==0);
 x.run(13020,74000);assert(!x.r.view().sampleFresh&&x.r.view().bpm==0);
}
void rejection(){for(int i=0;i<4;i++){Rig x;if(i==0)x.b.contact=false;if(i==1)x.b.flat=true;if(i==2)x.m.moving=true;if(i==3)x.m.missing=true;
 assert(x.r.start(0,true));x.run(20,20020);assert(x.r.view().phase==HealthPhase::Fault&&!x.r.view().heartRateValid&&!x.r.view().spo2Valid&&x.b.off()&&!x.r.awakeRequired());}}
void failures(){for(int i=0;i<4;i++){Rig x;assert(x.r.start(0,true));if(i==0)x.b.ambient=true;if(i==1)x.b.overflow=true;if(i==2)x.b.failRead=true;
 if(i==3){x.run(20,20);} x.run(i==3?200:20,200);assert(x.r.view().phase==HealthPhase::Fault&&!x.r.view().heartRateValid&&x.b.off()&&!x.r.awakeRequired());}
 Rig x;x.b.wrongId=true;assert(!x.r.start(0,true));assert(x.b.writes==0&&!x.m.started&&!x.r.awakeRequired());
}
void startupGrace(){Rig x;assert(x.r.start(0,true));x.b.empty=true;x.run(160,160);assert(x.r.active());x.run(180,280);assert(!x.r.active()&&x.r.failure()==Failure::Timing&&x.b.off());}
void cancel(){Rig x;assert(!x.r.start(0,false)&&x.b.writes==0);assert(x.r.start(0,true));x.run(20,2000);x.r.cancel(2010);
 assert(x.r.view().phase==HealthPhase::Off&&!x.r.view().sampleFresh&&x.b.off()&&!x.m.started&&!x.r.awakeRequired());
 assert(x.r.start(3000,true));x.run(3020,3060,false);assert(x.r.failure()==Failure::LowBattery&&x.b.off()&&!x.r.awakeRequired());}
void stopFault(){Rig x;assert(x.r.start(0,true));x.b.failStop=true;x.r.cancel(20);assert(x.r.awakeRequired()&&x.r.view().stopRequired&&x.retained.armed==lab::ppg::Armed);
 assert(!x.r.start(40,true));x.b.failStop=false;x.r.cancel(60);assert(!x.r.awakeRequired()&&x.b.off()&&x.retained.armed==0);
 Rig y;assert(y.r.start(0,true));y.m.failStop=true;y.r.cancel(30);assert(y.r.awakeRequired()&&y.b.off());y.m.failStop=false;y.r.cancel(40);assert(!y.r.awakeRequired());
 Rig z;z.retained={lab::ppg::Armed,~lab::ppg::Armed};z.b.reg[9]=3;z.b.reg[12]=38;z.b.reg[13]=38;z.r.recover(5);assert(z.b.off()&&z.retained.armed==0&&!z.r.awakeRequired());}
}
int main(){nominal();rejection();failures();startupGrace();cancel();stopFault();std::cout<<"PPG runtime: 6 groups PASS; physical provenance path mocked, 75 bpm synthetic pulse, SpO2 invalid absent calibration\n";}
