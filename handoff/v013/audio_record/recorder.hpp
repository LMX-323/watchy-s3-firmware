#pragma once
#include "audio_bus.hpp"
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace watchy_audio {
constexpr uint32_t SampleRate=16000, MaxMs=30000, MaxBytes=SampleRate*2*MaxMs/1000;
constexpr size_t BlockBytes=512;
inline void u16(uint8_t*p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline void u32(uint8_t*p,uint32_t v){u16(p,uint16_t(v));u16(p+2,uint16_t(v>>16));}
inline void wavHeader(uint8_t* p,uint32_t bytes){
  memcpy(p,"RIFF",4);u32(p+4,bytes+36);memcpy(p+8,"WAVEfmt ",8);
  u32(p+16,16);u16(p+20,1);u16(p+22,1);u32(p+24,SampleRate);
  u32(p+28,SampleRate*2);u16(p+32,2);u16(p+34,16);memcpy(p+36,"data",4);u32(p+40,bytes);
}
enum class End:uint8_t {None,Locked,Busy,NoSpace,Io,Timeout,Stopped,Completed,Unsafe};
enum class State:uint8_t {Idle,Active,Complete,Fault};
enum class Read:uint8_t {Data,Again,Error};
struct Status{State state=State::Idle;End end=End::None;uint32_t bytes=0;bool partial=false,stopUnverified=false;};
// Backend contract: mount+exclusive-open fresh pending file; commit ONLY after header sync,
// source shutdown verification and close. abort never renames/publishes nor deletes data.
template<class Backend> class Recorder {
  Backend& io_;Lease& lease_;Status status_{};uint32_t start_=0,last_=0;
  bool file_=false,mic_=false;uint8_t buf_[BlockBytes]{};
  void finish(End why,bool publish){
    bool off=true;
    if(mic_)off=io_.stopMic();
    mic_=false;
    status_.stopUnverified=!off;
    bool ok=publish&&off&&status_.bytes>0&&file_;
    if(ok){uint8_t h[44];wavHeader(h,status_.bytes);ok=io_.seek(0)&&io_.write(h,sizeof(h))==int(sizeof(h))&&io_.sync();}
    if(file_){bool closed=io_.close();ok=ok&&closed;file_=false;}
    bool unmounted=io_.unmount();ok=ok&&unmounted;
    if(ok)ok=io_.commit();
    status_.partial=!ok&&io_.pending();
    status_.state=ok?State::Complete:State::Fault;
    status_.end=!off?End::Unsafe:ok?why:publish?End::Io:why;
    if(off&&unmounted)lease_.release(Owner::Recorder);
  }
public:
  Recorder(Backend& b,Lease& l):io_(b),lease_(l){}
  const Status& status()const{return status_;}
  bool active()const{return status_.state==State::Active;}
  bool inhibitsSleep()const{return active()||status_.stopUnverified||lease_.owner()==Owner::Recorder;}
  uint32_t elapsed(uint32_t now)const{return active()?uint32_t(now-start_):status_.bytes/32;}
  bool start(uint32_t now,bool verified,bool physical,bool indicatorAck,bool safe){
    if(active()||status_.stopUnverified||lease_.owner()==Owner::Recorder)return false;
    if(!verified||!physical||!indicatorAck||!safe){status_={State::Fault,End::Locked};return false;}
    if(!lease_.acquire(Owner::Recorder)){status_={State::Fault,End::Busy};return false;}
    status_={};start_=last_=now;
    if(!io_.openNew(MaxBytes+44)){finish(End::NoSpace,false);return false;}
    file_=true;uint8_t h[44];wavHeader(h,0);memcpy(h,"PART",4);
    if(io_.write(h,sizeof(h))!=int(sizeof(h))||!io_.sync()){finish(End::Io,false);return false;}
    mic_=true; // stop even if partial initialization fails.
    if(!io_.startMic()){finish(End::Io,false);return false;}
    status_.state=State::Active;return true;
  }
  void tick(uint32_t now,bool safe){
    if(!active())return;
    if(!safe){finish(End::Unsafe,false);return;}
    if(uint32_t(now-start_)>=MaxMs){finish(End::Completed,true);return;}
    size_t n=0;Read r=io_.read(buf_,sizeof(buf_),n);
    if(r==Read::Error||n>sizeof(buf_)||(n&1)){finish(End::Io,false);return;}
    if(r==Read::Again||!n){if(uint32_t(now-last_)>1000)finish(End::Timeout,false);return;}
    last_=now;if(n>MaxBytes-status_.bytes)n=MaxBytes-status_.bytes;
    if(io_.write(buf_,n)!=int(n)){finish(End::Io,false);return;}
    status_.bytes+=uint32_t(n);
    if(status_.bytes>=MaxBytes)finish(End::Completed,true);
  }
  void stop(){if(active())finish(End::Stopped,true);}
  void abort(){if(active())finish(End::Unsafe,false);}
};
}
