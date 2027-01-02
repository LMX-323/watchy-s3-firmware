#include "wrist_adaptive_window.hpp"
#include <cassert>
#include <cstdio>
#include <random>
using namespace lab::wrist_motion;
static Pair p[1024];static Motion a[1024];static Sample s[Samples];static Workspace w;
static unsigned motionN=0;
static unsigned make(unsigned n,float hr,unsigned seed=1,float motionHz=1.8f,float artifact=0,float mg=0,bool pulse=true){
 std::mt19937 rng(seed);std::normal_distribution<float> noise(0,1.0f);
 for(unsigned k=0;k<n;++k){
  float t=k/Fs,beat=pulse?45*std::sin(2*Pi*hr*t):0,m=artifact*std::sin(2*Pi*motionHz*t);
  p[k]={{100+20*k,uint32_t(std::lround(85000+.75f*beat+.8f*m+noise(rng))),uint32_t(std::lround(120000+beat+m+noise(rng)))},uint16_t(k),0,true};
 }
 motionN=(120+n*20)/40+2;
 for(unsigned k=0;k<motionN;++k){
  uint32_t ms=40*k;float t=float(int(ms)-100)/1000;
  a[k]={ms,int16_t(std::lround(mg*std::sin(2*Pi*motionHz*t))),0,1000};
 }
 return motionN;
}
static AdaptiveResult run(unsigned n,Profile pr=Profile::W4K,bool wrist=true,bool off=true){return analyze(p,n,a,motionN,pr,wrist,off,s,w);}
static void positive(unsigned n,float hr,unsigned seed){
 make(n,hr,seed);auto v=run(n);
 if(v.reason!=AdaptiveReason::Ok||std::abs(int(v.estimate.bpm)-60*hr)>5)std::printf("unexpected n=%u hr=%f seed=%u reason=%u bpm=%u score=%f\n",n,hr,seed,unsigned(v.reason),v.estimate.bpm,v.estimate.score);
 assert(v.reason==AdaptiveReason::Ok&&std::abs(int(v.estimate.bpm)-60*hr)<=5);
}
int main(){
 unsigned pos=0,neg=0;
 for(unsigned n:{300u,350u,382u,450u,493u,500u})for(float hr:{.85f,1.05f,1.3f,1.8f,2.4f})for(unsigned seed=1;seed<=6;++seed){positive(n,hr,seed);++pos;}
 // Genuine end trim: no erased time in the retained run.
 make(500,1.1f);for(unsigned k=493;k<500;++k)p[k].admitted=false;auto q=run(500);assert(q.window.count==493&&q.reason==AdaptiveReason::Ok);++pos;
 // Interior missing samples and segment boundaries must never be bridged.
 make(500,1.1f);for(unsigned k=220;k<227;++k)p[k].admitted=false;q=run(500);assert(q.window.count==273&&q.reason==AdaptiveReason::NoWindow);++neg;
 make(500,1.1f);for(unsigned k=220;k<500;++k)++p[k].segment;q=run(500);assert(q.window.count==280&&q.reason==AdaptiveReason::NoWindow);++neg;
 make(500,1.1f);for(unsigned k=220;k<500;++k){p[k].p.atMs+=100;p[k].seq+=5;}q=run(500);assert(q.window.count<=280&&q.reason==AdaptiveReason::NoWindow);++neg;
 make(500,1.1f);for(unsigned k=220;k<500;++k)p[k].p.atMs+=20;q=run(500);assert(q.window.count<=280&&q.reason==AdaptiveReason::NoWindow);++neg;
 // Longest run wins (not the most favorable HR). Earliest wins ties.
 make(800,1.1f);p[400].admitted=false;q=run(800);assert(q.window.first==0&&q.window.count==400);++pos;
 // Missing trailing acceleration can trim only the overlapping tail.
 make(500,1.1f);while(motionN>2&&a[motionN-1].atMs>100+20*497)--motionN;q=run(500);assert(q.window.count<500&&q.window.count>=490&&q.reason==AdaptiveReason::Ok);++pos;
 make(500,1.1f);assert(run(500,Profile::W4K,true,false).reason==AdaptiveReason::Unsafe);++neg;
 assert(run(500,Profile::W4K,false,true).reason==AdaptiveReason::Unsafe);++neg;
 for(unsigned n:{300u,382u,493u,500u})for(unsigned seed=1;seed<=12;++seed){
  make(n,1.1f,seed,1.8f,0,0,false);assert(run(n).reason!=AdaptiveReason::Ok);++neg;
  make(n,1.1f,seed,1.1f,100,40,false);assert(run(n).reason!=AdaptiveReason::Ok);++neg;
  make(n,1.1f,seed,1.1f,100,200,true);assert(run(n).reason!=AdaptiveReason::Ok);++neg;
  make(n,1.1f,seed);for(unsigned j=n/2;j<n;++j){p[j].p.red+=10000;p[j].p.ir+=15000;}assert(run(n).reason!=AdaptiveReason::Ok);++neg;
  make(n,1.1f,seed);for(unsigned j=0;j<n;++j)p[j].p.red=170000-p[j].p.red;assert(run(n).reason!=AdaptiveReason::Ok);++neg;
  make(n,1.1f,seed);for(unsigned j=0;j<n;++j)p[j].p.ir=262143;assert(run(n).reason!=AdaptiveReason::Ok);++neg;
 }
 make(299,1.1f);assert(run(299).reason==AdaptiveReason::NoWindow);++neg;
 make(300,.65f);assert(run(300).reason!=AdaptiveReason::Ok);++neg;
 make(500,1.1f);a[10].atMs=a[9].atMs;assert(run(500).reason!=AdaptiveReason::Ok);++neg;
 std::printf("PASS adaptive-window: %u positive, %u reject; scratch %zu bytes; no real health data\n",pos,neg,sizeof(s)+sizeof(w));
}
