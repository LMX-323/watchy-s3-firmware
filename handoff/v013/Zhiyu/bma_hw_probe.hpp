#pragma once
#include <cstdint>
#include <cstddef>
namespace lab { namespace bmahwd {
// Source: BMA4 common register map (Bosch BMA456 SensorAPI), and 2017 BMA422
// legacy API. A family ID does not establish the exact chip or feature image.
// Only read regular registers, never feature memory, reset, IRQ or power writes.
enum class State:uint8_t { Busy,NoMatch,Ambiguous,IoError,Uninitialized,InitializedRaw,Changed };
struct Snapshot {
 State state=State::Busy;
 uint8_t address=0,id=0,internal=0,powerConfig=0,powerControl=0,accelConfig=0,accelRange=0;
 bool snapshotObserved=false,rawObserved=false;
 uint32_t sensorTime=0,rawFirst=0,rawSecond=0;
 // No field representing valid/verified step count; deliberately separate
 // from StepRuntime's software counter, journal, UI and scheduling state.
};
inline uint32_t le(const uint8_t* p,size_t n){
 uint32_t v=0;for(size_t i=0;i<n;++i)v|=uint32_t(p[i])<<(8*i);return v;
}
template<class Bus> Snapshot inspect(Bus& bus,bool exclusiveIdle){
 Snapshot out;
 if(!exclusiveIdle)return out;
 out.state=State::IoError;
 if(!bus.begin())return out;
 // The two known addresses, no general-purpose scan. Require two consistent
 // ID reads per address, reject ambiguity incl. a failed second ID on a match.
 constexpr uint8_t addresses[]={0x18,0x19};
 uint8_t found=0;
 for(uint8_t a:addresses){
  uint8_t first=0,second=0;
  const bool one=bus.read(a,0,&first,1);
  const bool two=bus.read(a,0,&second,1);
  if(one!=two||(one&&two&&first!=second)){out.state=State::Ambiguous;return out;}
  if(one&&two&&first==0x12){
   if(found){out.state=State::Ambiguous;return out;}
   found=a;
  }
 }
 if(!found){out.state=State::NoMatch;return out;}
 out.address=found;out.id=0x12;
 auto read=[&](uint8_t r,uint8_t* data,size_t n){return bus.read(found,r,data,n);};
 uint8_t p[2]{},c[2]{},t[3]{},internal=0,id=0,confirm[2]{};
 if(!read(0x2a,&out.internal,1)||!read(0x7c,p,2)||!read(0x40,c,2)||
    !read(0x18,t,3)||!read(0x2a,&internal,1)||!read(0,&id,1)||!read(0x7c,confirm,2))return out;
 if(internal!=out.internal||id!=out.id||p[0]!=confirm[0]||p[1]!=confirm[1]){
  out.state=State::Changed;return out;
 }
 out.powerConfig=p[0];out.powerControl=p[1];out.accelConfig=c[0];out.accelRange=c[1];
 out.sensorTime=le(t,3);out.snapshotObserved=true;
 // Exact status expected by legacy Bosch upload completion; do not mask other
 // status bits and do not touch counter registers when initialization is unknown.
 if(out.internal!=0x01){out.state=State::Uninitialized;return out;}
 uint8_t first[4]{},second[4]{};
 if(!read(0x1e,first,4)||!read(0x1e,second,4)||!read(0x2a,&internal,1)||
    !read(0,&id,1)||!read(0x7c,confirm,2))return out;
 if(internal!=0x01||id!=out.id||p[0]!=confirm[0]||p[1]!=confirm[1]){
  out.state=State::Changed;return out;
 }
 const uint32_t a=le(first,4),b=le(second,4);
 // A discontinuity cannot prove a wrap or real steps; suppress raw output.
 if(b<a||b-a>8){out.state=State::Changed;return out;}
 out.rawFirst=a;out.rawSecond=b;out.rawObserved=true;out.state=State::InitializedRaw;
 return out;
}
}}
