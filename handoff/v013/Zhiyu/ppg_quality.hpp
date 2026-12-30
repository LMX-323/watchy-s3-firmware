#pragma once
#include "health.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace lab { namespace ppg {
enum class Quality:uint8_t{NotRun,Complete,Count,Contact,Drift,Perfusion,CrossCorrelation,Period,Consistency,Ratio};
namespace quality {
struct Linear {
 double avg=0,slope=0,center=0,energy=0;
};
inline Linear fit(const uint32_t*x,size_t first,size_t n)noexcept {
 Linear a; a.center=double(n-1)/2.0;
 double total=0,sxy=0,sxx=0;
 for(size_t i=0;i<n;++i){double t=double(i)-a.center,y=double(x[first+i]);total+=y;sxy+=t*y;sxx+=t*t;}
 a.avg=total/double(n);a.slope=sxx>0?sxy/sxx:0;
 for(size_t i=0;i<n;++i){double y=double(x[first+i])-a.avg-a.slope*(double(i)-a.center);a.energy+=y*y;}
 return a;
}
inline double ac(const uint32_t*x,size_t base,size_t i,const Linear&a)noexcept {
 return double(x[base+i])-a.avg-a.slope*(double(i)-a.center);
}
inline double corrLag(const uint32_t*x,size_t base,size_t n,int lag,const Linear&a)noexcept {
 double xy=0,xx=0,yy=0;
 for(size_t i=static_cast<size_t>(lag);i<n;++i){
  double m=ac(x,base,i,a),q=ac(x,base,i-static_cast<size_t>(lag),a);xy+=m*q;xx+=m*m;yy+=q*q;
 }
 return xx>0&&yy>0?xy/std::sqrt(xx*yy):-1;
}
struct Period {int lag=0;double strength=0;};
inline Period period(const uint32_t*x,size_t base,size_t n,const Linear&a)noexcept {
 // 35..200 bpm at 50 Hz. Prefer the earliest strong local autocorrelation
 // maximum over its harmonics; reject monotonically correlated drift.
 constexpr int minLag=15,maxLag=86;
 double scores[maxLag+2]{};
 for(int lag=minLag-1;lag<=maxLag+1;++lag)scores[lag]=corrLag(x,base,n,lag,a);
 double max=0;
 for(int l=minLag;l<=maxLag;++l)
  if(scores[l]>=scores[l-1]&&scores[l]>scores[l+1]&&scores[l]>max)max=scores[l];
 if(max<0.66)return {};
 for(int l=minLag;l<=maxLag;++l)
  if(scores[l]>=scores[l-1]&&scores[l]>scores[l+1]&&scores[l]>=0.66&&scores[l]>=0.85*max){
   if(n<static_cast<size_t>(l)*2u+20u)return {};
   Period out;out.lag=l;out.strength=scores[l];return out;
  }
 return {};
}

inline bool perfusion(const Linear& a,size_t n,double& p){
 if(a.avg<=0||a.energy<=0)return false;
 p=std::sqrt(a.energy/double(n))/a.avg;
 return std::isfinite(p)&&p>=0.0015&&p<=0.10;
}
inline bool drift(const Linear& a,size_t n){return a.avg<=0||std::abs(a.slope)*n/a.avg>0.06;}
inline double cross(const uint32_t*ir,const uint32_t*red,size_t first,size_t n,const Linear&a,const Linear&b){
 double xy=0;
 for(size_t i=0;i<n;++i)xy+=ac(ir,first,i,a)*ac(red,first,i,b);
 return a.energy>0&&b.energy>0?xy/std::sqrt(a.energy*b.energy):-1;
}
// Symmetric 5-point low-pass (unity DC, no phase shift; >0.83 gain at 200 bpm).
// Keep raw contact, drift and maximum-amplitude checks before filtering.
inline void smooth(uint32_t*x,size_t n){
 if(n<5)return;
 uint32_t ring[5]={x[0],x[1],x[2],x[3],x[4]};
 uint32_t sum=ring[0]+ring[1]+ring[2]+ring[3]+ring[4];
 for(size_t i=2;i+2<n;++i){
  x[i]=(sum+2)/5;
  if(i+3<n){const size_t oldest=(i-2)%5;sum-=ring[oldest];ring[oldest]=x[i+3];sum+=ring[oldest];}
 }
}
}
class WristWindow{
public:
 static constexpr size_t Samples=500;
 size_t count()const{return n_;}
 void clear(){std::fill(red_,red_+Samples,0u);std::fill(ir_,ir_+Samples,0u);n_=0;}
 bool add(uint32_t r,uint32_t i){
  if(n_>=Samples||r>262143||i>262143)return false;
  red_[n_]=r;ir_[n_]=i;++n_;return true;
 }
 watchy::health::Estimate estimate(Quality& q){
  using namespace quality;
  q=Quality::Count;if(n_!=Samples)return {};
  q=Quality::Contact;
  for(size_t i=0;i<n_;++i)if(red_[i]<12000||red_[i]>240000||ir_[i]<12000||ir_[i]>240000)return {};
  auto a=fit(ir_,0,n_),b=fit(red_,0,n_);
  q=Quality::Drift;if(drift(a,n_)||drift(b,n_))return {};
  double pi=0,pr=0;
  q=Quality::Perfusion;if(!perfusion(a,n_,pi)||!perfusion(b,n_,pr))return {};
  smooth(ir_,n_);smooth(red_,n_);
  a=fit(ir_,0,n_);b=fit(red_,0,n_);
  if(!perfusion(a,n_,pi)||!perfusion(b,n_,pr))return {};
  q=Quality::CrossCorrelation;if(cross(ir_,red_,0,n_,a,b)<0.60)return {};
  q=Quality::Period;const auto whole=period(ir_,0,n_,a),red=period(red_,0,n_,b);
  if(!whole.lag||!red.lag)return {};
  const double bpm=3000.0/whole.lag,ratio=pr/pi;
  q=Quality::Consistency;
  if(bpm<35||bpm>200||std::abs(3000.0/red.lag-bpm)>8.0)return {};
  constexpr size_t half=Samples/2;
  for(size_t first:{size_t(0),half}){
   const auto ai=fit(ir_,first,half),ar=fit(red_,first,half);
   double hi=0,hr=0;
   if(drift(ai,half)||drift(ar,half)||!perfusion(ai,half,hi)||!perfusion(ar,half,hr)){q=Quality::Perfusion;return {};}
   if(cross(ir_,red_,first,half,ai,ar)<0.60){q=Quality::CrossCorrelation;return {};}
   const auto i=period(ir_,first,half,ai),r=period(red_,first,half,ar);
   if(!i.lag||!r.lag){q=Quality::Period;return {};}
   if(std::abs(3000.0/i.lag-bpm)>8.0||std::abs(3000.0/r.lag-bpm)>8.0||std::abs((hr/hi)/ratio-1.0)>0.35)return {};
  }
  q=Quality::Ratio;if(!std::isfinite(ratio)||ratio<0.1||ratio>5.0)return {};
  watchy::health::Estimate e;e.heartRateValid=e.ratioValid=true;e.bpm=uint16_t(std::lround(bpm));e.ratioMilli=uint16_t(std::lround(ratio*1000));q=Quality::Complete;
  return e; // Physical board calibration is absent; SpO2 always invalid.
 }
private:
 uint32_t red_[Samples]{},ir_[Samples]{};size_t n_=0;
};
static_assert(sizeof(WristWindow)<4200,"bounded no-PSRAM sample window");
}}
