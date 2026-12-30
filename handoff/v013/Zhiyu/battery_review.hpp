#pragma once
#include "battery_observation.hpp"
namespace lab { namespace battery {
struct CalReview {bool plausible=false,fitOk=false,uiReady=false;int predicted=0,residual=0;Calibration c;const char* why="invalid";};
// Deliberate inspection of three independently measured pairs, never a write
// or automatic calibration. Low/high form a line; third is a held-out check.
inline CalReview review(int al,int vl,int ah,int vh,int ac,int vc,int declaredCharge){
 CalReview r;r.c.adcLow=al;r.c.cellLow=vl;r.c.adcHigh=ah;r.c.cellHigh=vh;r.c.chargeActive=declaredCharge;
 if(declaredCharge< -1||declaredCharge>1){r.why="charge-level-invalid";return r;}
 if(al<AdcMinMv||ah>AdcMaxMv||ac<AdcMinMv||ac>AdcMaxMv){r.why="adc-out-of-range-no-fit";return r;}
 if(vl<3000||vh>4450||vc<3000||vc>4450||vl<al||vh<ah||vc<ac){r.why="cell-range-or-divider";return r;}
 if(!(al<ac&&ac<ah&&vl<vc&&vc<vh)||ah-al<100||vh-vl<300){r.why="insufficient-monotonic-span";return r;}
 r.plausible=true;r.predicted=vl+int((int64_t(ac-al)*(vh-vl)+(ah-al)/2)/(ah-al));r.residual=vc-r.predicted;
 if(r.residual< -50||r.residual>50){r.why="independent-check-error";return r;}
 r.fitOk=true;r.uiReady=r.c.valid();r.why=r.uiReady?"candidate-check-passed-not-applied":declaredCharge<0?"fit-only-charge-polarity-unverified":"fit-only-ui-span-inadequate";return r;
}
inline bool parseReview(const char* s,int (&v)[7]){
 if(!s)return false;
 for(unsigned i=0;i<7;i++){
  while(*s==' ')++s;
  bool neg=false;if(*s=='-'){neg=true;++s;}
  if(*s<'0'||*s>'9')return false;
  unsigned value=0,n=0;
  while(*s>='0'&&*s<='9'){if(++n>5)return false;value=value*10+unsigned(*s++-'0');}
  if((i<6&&neg)||value>10000)return false;
  v[i]=neg?-int(value):int(value);if(i<6&&*s!=' ')return false;
 }
 while(*s==' ')++s;
 return *s==0;
}
}}
