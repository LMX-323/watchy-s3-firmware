#include "event_density.hpp"
#include <cassert>
#include <cstdio>
using namespace lab::d8b;
static Workspace w;
static float r[650],ir[650],mo[650],shape[650],spec[145],ac[145];
int main(){
 const float pi=3.14159265359f;
 for(int bpm:{45,60,75,100,130,165}){
  for(int i=0;i<650;i++){r[i]=.025f*std::sin(2*pi*i/50*bpm/60);ir[i]=.037f*std::sin(2*pi*i/50*bpm/60+.02f);mo[i]=0;shape[i]=1;}
  for(int i=0;i<145;i++){spec[i]=std::exp(-std::pow((i+36-bpm)/4.f,2));ac[i]=spec[i];}
  auto q=w.evaluate({r,ir,mo,shape,spec,ac,650,50});
  printf("bpm %d candidate %d reason %d quality %.5f raw %.5f count %.3f\n",bpm,q.bpm,int(q.reason),q.quality,q.statistical,q.count);
  fflush(stdout);assert(q.reason==Reason::Accepted&&std::abs(q.bpm-bpm)<=10);
 }
 for(auto &v:r)v=0;
 for(auto &v:ir)v=0;
 auto q=w.evaluate({r,ir,mo,shape,spec,ac,650,50});assert(q.bpm==0);
 q=w.evaluate({r,ir,mo,shape,spec,ac,200,50});assert(q.reason==Reason::Invalid);
 r[10]=NAN;q=w.evaluate({r,ir,mo,shape,spec,ac,650,50});assert(q.reason==Reason::Invalid);
 printf("pass; workspace=%zu bytes\n",sizeof(Workspace));
}


