#pragma once
#include "wrist_motion_spectrum.hpp"
namespace lab { namespace wrist_motion {
struct Optical{uint32_t atMs,red,ir;};
struct Motion{uint32_t atMs;int16_t xMg,yMg,zMg;};
enum class Align:uint8_t{Ok,Count,OpticalTiming,MotionTiming,Uncovered,MotionRange};
inline Align align(const Optical* p,unsigned n,const Motion* a,unsigned m,Sample* out){
 if(!p||!a||!out||n!=Samples||m<2||m>1024)return Align::Count;
 // Time values must be sample times, not repeated FIFO polling timestamps.
 if(p[n-1].atMs<=p[0].atMs||p[n-1].atMs-p[0].atMs<9400||p[n-1].atMs-p[0].atMs>10600)return Align::OpticalTiming;
 for(unsigned i=1;i<n;++i)if(p[i].atMs<=p[i-1].atMs||p[i].atMs-p[i-1].atMs>60)return Align::OpticalTiming;
 for(unsigned i=0;i<m;++i){if(i&&a[i].atMs<=a[i-1].atMs)return Align::MotionTiming;if(std::abs(int(a[i].xMg))>4000||std::abs(int(a[i].yMg))>4000||std::abs(int(a[i].zMg))>4000)return Align::MotionRange;}
 unsigned j=0;for(unsigned i=0;i<n;++i){
  const uint32_t t=p[i].atMs;if(t<a[0].atMs||t>a[m-1].atMs)return Align::Uncovered;
  while(j+1<m&&a[j+1].atMs<t)++j;
  if(j+1==m)return Align::Uncovered;
  const unsigned gap=a[j+1].atMs-a[j].atMs;
  if(gap>60)return Align::MotionTiming;
  const float f=float(t-a[j].atMs)/gap;
  auto lerp=[f](int16_t x,int16_t y){return int16_t(std::lround(x+(y-x)*f));};
  out[i]={p[i].red,p[i].ir,lerp(a[j].xMg,a[j+1].xMg),lerp(a[j].yMg,a[j+1].yMg),lerp(a[j].zMg,a[j+1].zMg)};
 }
 return Align::Ok;
}
}}
