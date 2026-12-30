#include "old_ppg_quality.hpp"
#include "ppg_quality.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
 const double pi=3.141592653589793;
 unsigned accepted=0,rejected=0;
 for(int bpm:{40,45,60,75,90,120,150,180,196})for(int amp:{40,100,300,700,1500,12000})for(int scenario=0;scenario<7;++scenario){
  lab::oldppg::WristWindow old;lab::ppg::WristWindow candidate;
  for(unsigned k=0;k<500;++k){
   const double t=k/50.,p=t*2*pi*bpm/60.,w=std::sin(p)+0.10*std::sin(2*p+0.2);
   double r=70000+amp*w,i=90000+1.2*amp*w;
   if(scenario==1)r+=amp*0.9*std::cos(2*pi*20*t);
   if(scenario==2)i=90000+1.2*amp*std::sin(p*1.3);
   if(scenario==3)r+=1200*t;
   if(scenario==4)r=70000-amp*w;
   if(scenario==5&&k>250)i=90000+1.2*amp*std::sin(p*1.1);
   if(scenario==6)r=0;
   assert(old.add(uint32_t(r),uint32_t(i))&&candidate.add(uint32_t(r),uint32_t(i)));
  }
  lab::oldppg::Quality oq;lab::ppg::Quality cq;
  const auto a=old.estimate(oq),b=candidate.estimate(cq);
  assert(a.heartRateValid==b.heartRateValid&&a.ratioValid==b.ratioValid&&a.spo2Valid==b.spo2Valid&&a.bpm==b.bpm&&a.ratioMilli==b.ratioMilli);
  if(a.heartRateValid)++accepted;else ++rejected;
 }
 printf("PASS strict backward equivalence: %u accepted and %u rejected (378 fixtures), identical validity, HR, R, SpO2; manual fallbacks excluded\n",accepted,rejected);
}
