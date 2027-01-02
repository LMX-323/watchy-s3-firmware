#pragma once
#include <stdint.h>
#include "battery_observation.hpp"
namespace lab{namespace healthgate{
// Pure policy, independently testable. Ordinary traffic may run once a
// session starts; idle is only an admission requirement. Generation changes
// (including disconnect/reconnect) invalidate the acquisition.
inline bool bleAllowed(bool started,bool unsafe,bool wanted,bool synced,bool lost,
  bool ready,bool trusted,bool challenge,bool fault,bool stopping,bool fresh,
  bool idle,bool continuing,uint32_t generation,uint32_t initialGeneration){
 if(unsafe||fault||stopping)return false;
 if(continuing&&initialGeneration!=generation)return false;
 if(!started)return generation==0;
 return wanted&&synced&&!lost&&ready&&trusted&&!challenge&&fresh&&generation!=0&&(continuing||idle);
}
// Preserve known low/invalid legacy bars as a hard denial even when a
// separate empirical estimate exists. Unknown isn't a valid reserve.
inline bool reserve(bool known,unsigned bars,bool estimate,unsigned pct,bool saturated){
 if(known&&(bars==0||bars>3))return false;
 if(estimate)return pct>=20&&pct<=100&&(!saturated||(!known&&pct==100));
 return !saturated&&known&&bars>0;
}
inline bool backgroundPower(const battery::Observation& o){
 return !o.charging&&reserve(o.known,o.bars,o.pctKnown,o.pct,o.pctSaturated);
}
// Preserve manually supervised short measurement when power is unknown,
// but any known low or malformed reading denies it unless USB is present.
inline bool manualPower(bool known,unsigned bars,bool estimate,unsigned pct,bool saturated){
 if(!known&&!estimate)return !saturated;
 return reserve(known,bars,estimate,pct,saturated);
}
}}
