#pragma once
#include "ppg_wrist_spectrum.hpp"
#include "ppg_reference_curve.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

// Experimental reference ONLY. The merchant's public ADI MAX30101 curve
// has an engineering intercept adjustment against a small independent wearable
// comparison, limited to the observed normal-oxygen optical ratio interval.
// This is NOT a clinical calibration, and is not a calibrated wrist conversion.
// Never extrapolate, clip, or promote the percentage to medical-valid SpO2.
// https://www.analog.com/en/resources/technical-articles/guidelines-for-spo2-measurement--maxim-integrated.html
// Beat extraction inspired by AC/DC valley-to-valley amplitude (Maxim reference
// MAXREFDES117, SparkFun spo2_algorithm.cpp). Independent implementation.
namespace lab { namespace spo2ref {
struct Result {uint16_t ratioMilli=0;uint8_t referencePct=0,beats=0;};
inline double filtered(const uint32_t*x,size_t n,size_t j){
 double v=0;for(int k=-2;k<=2;++k){const int ix=std::max(0,std::min(int(n)-1,int(j)+k));v+=x[ix];}return v/5;
}
inline double median(double* p,size_t n){std::sort(p,p+n);return n%2?p[n/2]:(p[n/2-1]+p[n/2])*.5;}
struct Beat {double ratio=0;bool valid=false;};
inline Beat beat(const uint32_t*r,const uint32_t*i,size_t n,size_t lo,size_t hi){
 if(hi<=lo+8||hi>=n)return {};
 const double r0=filtered(r,n,lo),r1=filtered(r,n,hi),i0=filtered(i,n,lo),i1=filtered(i,n,hi);
 double rm=0,im=0,ra=0,ia=0,rr=0,ii=0,ri=0;size_t rp=0,ip=0;
 for(size_t j=lo;j<=hi;++j){
  const double u=double(j-lo)/(hi-lo),rv=filtered(r,n,j),iv=filtered(i,n,j);
  const double ar=rv-(r0+(r1-r0)*u),ai=iv-(i0+(i1-i0)*u);
  rm+=rv;im+=iv;rr+=ar*ar;ii+=ai*ai;ri+=ar*ai;
  if(ar>ra){ra=ar;rp=j;}if(ai>ia){ia=ai;ip=j;}
 }
 rm/=hi-lo+1;im/=hi-lo+1;
 if(rm<=0||im<=0||ra<30||ia<30||ra/rm<.0005||ia/im<.0005||ra/rm>.10||ia/im>.10||rr<=0||ii<=0||ri/std::sqrt(rr*ii)<.75||std::abs(int(rp)-int(ip))>.20*(hi-lo))return {};
 const double q=(ra/rm)/(ia/im);return {q,std::isfinite(q)&&q>=.1&&q<=5};
}
inline Result estimate(const uint32_t*red,const uint32_t*ir,size_t n,uint16_t bpm,uint16_t spectralRatioMilli){
 if(n!=500||bpm<40||bpm>200||spectralRatioMilli<100||spectralRatioMilli>5000)return {};
 // The caller has already corroborated the pulse spectrum and physical motion.
 // Recheck input contact and use only the predetermined final eight seconds.
 for(size_t j=0;j<n;++j)if(red[j]<12000||red[j]>240000||ir[j]<12000||ir[j]>240000)return {};
 red+=100;ir+=100;n-=100;
 const auto tr=wrist_spectrum::trend(red,n,true),ti=wrist_spectrum::trend(ir,n,true);
 if(!tr.valid||!ti.valid)return {};
 auto val=[&](size_t j){return filtered(ir,n,j)-ti.mean-ti.slope*(double(j)-(n-1)*.5);};
 auto trough=[&](size_t a,size_t b){size_t best=n;double v=0;
  a=std::max<size_t>(2,a);b=std::min(n-3,b);
  for(size_t j=a;j<=b;++j){const double x=val(j);if(x<=val(j-1)&&x<val(j+1)&&(best==n||x<v)){best=j;v=x;}}
  return best;
 };
 const double period=3000./bpm;size_t prev=trough(2,size_t(std::ceil(period))+2);if(prev==n)return {};
 double values[32]{},first[32]{},second[32]{};size_t total=0,valid=0,n1=0,n2=0;
 for(size_t k=0;k<32;++k){
  const size_t lo=prev+size_t(std::ceil(.70*period)),hi=prev+size_t(std::floor(1.30*period));
  if(lo>=n-3)break;
  if(hi>=n-2)break; // no incomplete final cycle
  const size_t next=trough(lo,hi);if(next==n)return {};
  ++total;const auto b=beat(red,ir,n,prev,next);
  if(b.valid){values[valid++]=b.ratio;if((prev+next)/2<n/2)first[n1++]=b.ratio;else second[n2++]=b.ratio;}
  prev=next;
 }
 if(valid<4||valid*10<total*7||n1<2||n2<2)return {};
 const double r=median(values,valid),s=spectralRatioMilli/1000.;
 if(std::abs(r/s-1)>.20||std::abs(median(first,n1)/r-1)>.20||std::abs(median(second,n2)/r-1)>.20)return {};
 unsigned inliers=0;for(size_t j=0;j<valid;++j)if(std::abs(values[j]/r-1)<=.15)++inliers;
 if(inliers*5<valid*4)return {};
 // A valid optical ratio is distinct from an experimental percentage; a
 // ratio outside the engineering comparison interval does not make HR invalid.
 const auto milli=uint16_t(std::lround(1000*r));
 return {milli,referencePercentMilli(milli),uint8_t(valid)};
}
}}
