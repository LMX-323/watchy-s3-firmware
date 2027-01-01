#include "wrist_motion_align.hpp"
#include <cassert>
#include <cstdio>
using namespace lab::wrist_motion;
static Optical p[Samples];static Motion a[252];static Sample s[Samples];
int main(){
 for(unsigned i=0;i<Samples;++i)p[i]={100u+i*20u,80000u+i,120000u+i};
 for(unsigned i=0;i<252;++i)a[i]={80u+i*40u,int16_t(i*2),-100,1000};
 assert(align(p,Samples,a,252,s)==Align::Ok);assert(s[0].xMg==1&&s[0].red==80000&&s[499].xMg==500&&s[499].ir==120499);
 assert(align(p,499,a,252,s)==Align::Count);assert(align(p,Samples,a+1,251,s)==Align::Uncovered);assert(align(p,Samples,a,250,s)==Align::Uncovered);
 p[1].atMs=p[0].atMs;assert(align(p,Samples,a,252,s)==Align::OpticalTiming);p[1].atMs=120;
 a[5].atMs=a[4].atMs;assert(align(p,Samples,a,252,s)==Align::MotionTiming);a[5].atMs=280;
 a[5].atMs+=30;assert(align(p,Samples,a,252,s)==Align::MotionTiming);a[5].atMs=280;
 a[5].xMg=5000;assert(align(p,Samples,a,252,s)==Align::MotionRange);a[5].xMg=10;
 puts("PASS alignment: genuine optical samples retained, bounded motion interpolation, missing brackets/timing gaps/range rejected");
}
