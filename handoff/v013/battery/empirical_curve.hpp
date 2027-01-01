#pragma once
#include <stdint.h>
namespace lab { namespace battery {
// ADC-pin runtime estimate, not calibrated cell SOC. Upper knots extrapolated.
// Confirmed clipping is deliberately a display-only 100%.
struct CurveKnot { uint16_t mv; uint8_t pct; };
constexpr CurveKnot EmpiricalCurve[]={{2800,0},{2874,10},{2909,20},{2938,30},{2973,40},{3001,50},{3038,60},{3076,70},{3120,80},{3166,90},{3209,100}};
constexpr int EmpiricalStopMv=2800,EmpiricalFloorMv=2100,EmpiricalHighMv=3134;
inline uint8_t empiricalPercent(int mv){
 if(mv<=EmpiricalCurve[0].mv)return 0;
 for(unsigned i=1;i<sizeof(EmpiricalCurve)/sizeof(EmpiricalCurve[0]);++i){
  const auto lo=EmpiricalCurve[i-1],hi=EmpiricalCurve[i];
  if(mv<=hi.mv)return uint8_t(lo.pct+(10*(mv-lo.mv)+(hi.mv-lo.mv)/2)/(hi.mv-lo.mv));
 }
 return 100;
}
inline uint8_t empiricalBars(unsigned p){return p==0?0:p<=33?1:p<=66?2:3;}
}}
