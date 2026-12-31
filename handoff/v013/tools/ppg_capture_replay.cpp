#include "ppg_quality.hpp"
#include "ppg_replay_baseline.hpp"
#include <iostream>
#include <cstdio>
int main(){
 unsigned manual=0,quiet=0;
 if(!(std::cin>>manual>>quiet)||manual>1||quiet>1)return 2;
 lab::baseline_ppg::WristWindow baseline;
 lab::ppg::WristWindow candidate;
 for(unsigned k=0;k<500;++k){
  uint32_t red=0,ir=0;
  if(!(std::cin>>red>>ir)||!baseline.add(red,ir)||!candidate.add(red,ir))return 3;
 }
 unsigned extra;if(std::cin>>extra)return 4;
 lab::baseline_ppg::Quality bq;lab::baseline_ppg::QualityDetail bd;
 lab::ppg::Quality cq;lab::ppg::QualityDetail cd;
 const auto b=baseline.estimate(bq,bd,manual,quiet),c=candidate.estimate(cq,cd,manual,quiet);
 auto emit=[](const watchy::health::Estimate&e,unsigned q){
   std::printf("{\"hr\":%s,\"bpm\":%u,\"ratio_valid\":%s,\"ratio_milli\":%u,\"quality\":%u}",e.heartRateValid?"true":"false",e.bpm,e.ratioValid?"true":"false",e.ratioMilli,q);
 };
 std::printf("{\"baseline\":");emit(b,unsigned(bq));std::printf(",\"pr14\":");emit(c,unsigned(cq));std::printf(",\"pr14_stage\":%u}\n",unsigned(cd.stage));
}
