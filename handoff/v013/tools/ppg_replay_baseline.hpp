// PR10 c5f20267aa13ba342486d1796a0d904cb510f9fc: ppg_quality.hpp; only namespace isolation for offline replay.
#pragma once
#include "health.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace lab { namespace baseline_ppg {
enum class Quality:uint8_t{NotRun,Complete,Count,Contact,Drift,Perfusion,CrossCorrelation,Period,Consistency,Ratio,HeartOnly,HeartIrOnly};
// Quantized amplitude category only: no waveform/physiological values.
enum class PiBand:uint8_t{Unknown,Zero,BelowWeak,Weak,Normal,High};
struct QualityDetail{PiBand rawRed=PiBand::Unknown,rawIr=PiBand::Unknown,filteredRed=PiBand::Unknown,filteredIr=PiBand::Unknown,half1Red=PiBand::Unknown,half1Ir=PiBand::Unknown,half2Red=PiBand::Unknown,half2Ir=PiBand::Unknown;bool weakAttempt=false,irAttempt=false;};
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

inline PiBand perfusionBand(const Linear& a,size_t n,double& p){
 if(a.avg<=0||a.energy<=0)return PiBand::Zero;
 p=std::sqrt(a.energy/double(n))/a.avg;
 if(!std::isfinite(p)||p<=0)return PiBand::Zero;
 if(p>0.10)return PiBand::High;
 if(p<0.0005)return PiBand::BelowWeak;
 return p<0.0015?PiBand::Weak:PiBand::Normal;
}
inline bool weakBand(PiBand p){return p==PiBand::Weak||p==PiBand::Normal;}
inline bool lowBand(PiBand p){return p==PiBand::Zero||p==PiBand::BelowWeak;}
inline bool notHigh(PiBand p){return p!=PiBand::Unknown&&p!=PiBand::High;}
// Independent time-domain peak agreement for the single-channel route.
// Ignore tiny or secondary local maxima; require an unbroken train of
// pronounced peaks, regular intervals and rate agreement with autocorrelation.
inline bool peakTrain(const uint32_t*x,size_t n,const Linear&a,int lag,double bpm){
 if(!lag||a.energy<=0)return false;
 const double floor=0.55*std::sqrt(a.energy/double(n));
 int last=-1;unsigned intervals=0;double sum=0;
 for(size_t i=1;i+1<n;++i){
  const double v=ac(x,0,i,a);
  if(v<floor||v<ac(x,0,i-1,a)||v<=ac(x,0,i+1,a))continue;
  if(last>=0){
   const int delta=int(i)-last;
   if(delta<0.65*lag)continue;
   if(delta>1.30*lag)return false;
   sum+=delta;++intervals;
  }
  last=int(i);
 }
 return intervals>=3&&std::abs(3000.0/(sum/intervals)-bpm)<=4.0;
}
inline bool absoluteFloor(const Linear&a,size_t n){return std::sqrt(a.energy/double(n))>=20.0;}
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
 watchy::health::Estimate estimate(Quality& q){QualityDetail d;return estimate(q,d,false,false);}
 watchy::health::Estimate estimate(Quality& q,QualityDetail& d,bool manualWeak,bool irMotionQuiet=false){
  using namespace quality;
  d={};q=Quality::Count;if(n_!=Samples)return {};
  q=Quality::Contact;
  for(size_t i=0;i<n_;++i)if(red_[i]<12000||red_[i]>240000||ir_[i]<12000||ir_[i]>240000)return {};
  auto a=fit(ir_,0,n_),b=fit(red_,0,n_);
  double pi=0,pr=0,rawPi=0,rawPr=0;
  d.rawIr=perfusionBand(a,n_,rawPi);d.rawRed=perfusionBand(b,n_,rawPr);
  q=Quality::Drift;if(drift(a,n_)||drift(b,n_))return {};
  q=Quality::Perfusion;
  const bool rawStrict=d.rawIr==PiBand::Normal&&d.rawRed==PiBand::Normal;
  const bool rawIrCandidate=manualWeak&&irMotionQuiet&&d.rawIr==PiBand::Normal&&notHigh(d.rawRed);
  if(!rawStrict&&(!manualWeak||!weakBand(d.rawIr)||!weakBand(d.rawRed))&&!rawIrCandidate)return {};
  const bool rawFloor=absoluteFloor(a,n_)&&absoluteFloor(b,n_);
  const bool rawIrFloor=absoluteFloor(a,n_);
  smooth(ir_,n_);smooth(red_,n_);
  a=fit(ir_,0,n_);b=fit(red_,0,n_);
  d.filteredIr=perfusionBand(a,n_,pi);d.filteredRed=perfusionBand(b,n_,pr);
  if((!weakBand(d.filteredIr)||!weakBand(d.filteredRed))&&!rawIrCandidate)return {};
  constexpr size_t half=Samples/2;
  const auto i1=fit(ir_,0,half),r1=fit(red_,0,half);
  const auto i2=fit(ir_,half,half),r2=fit(red_,half,half);
  double hi1=0,hr1=0,hi2=0,hr2=0;
  d.half1Ir=perfusionBand(i1,half,hi1);d.half1Red=perfusionBand(r1,half,hr1);
  d.half2Ir=perfusionBand(i2,half,hi2);d.half2Red=perfusionBand(r2,half,hr2);
  if(drift(i1,half)||drift(r1,half)||drift(i2,half)||drift(r2,half))return {};
  const bool strict=rawStrict&&d.filteredIr==PiBand::Normal&&d.filteredRed==PiBand::Normal&&
    d.half1Ir==PiBand::Normal&&d.half1Red==PiBand::Normal&&d.half2Ir==PiBand::Normal&&d.half2Red==PiBand::Normal;
  const bool pairedWeak=manualWeak&&weakBand(d.rawIr)&&weakBand(d.rawRed)&&weakBand(d.filteredIr)&&weakBand(d.filteredRed)&&
    weakBand(d.half1Ir)&&weakBand(d.half1Red)&&weakBand(d.half2Ir)&&weakBand(d.half2Red)&&rawFloor&&
    absoluteFloor(a,n_)&&absoluteFloor(b,n_)&&absoluteFloor(i1,half)&&absoluteFloor(r1,half)&&absoluteFloor(i2,half)&&absoluteFloor(r2,half);
  // IR-only is only if RED was genuinely too weak to provide corroboration,
  // NOT if it provided an adequate but conflicting pulse, drift or high PI.
  // IR itself retains the original 0.15%-10% floor and a stricter motion,
  // periodicity, peak-train consistency and absolute-amplitude gate.
  const bool redTooWeak=d.rawRed!=PiBand::Normal&&lowBand(d.filteredRed)&&d.half1Red!=PiBand::Normal&&d.half2Red!=PiBand::Normal;
  const bool irOnly=!strict&&!pairedWeak&&rawIrCandidate&&rawIrFloor&&redTooWeak&&
    notHigh(d.rawRed)&&notHigh(d.filteredRed)&&notHigh(d.half1Red)&&notHigh(d.half2Red)&&
    d.filteredIr==PiBand::Normal&&d.half1Ir==PiBand::Normal&&d.half2Ir==PiBand::Normal&&
    absoluteFloor(a,n_)&&absoluteFloor(i1,half)&&absoluteFloor(i2,half);
  if(irOnly){
   d.irAttempt=true;q=Quality::Period;
   const Period all=period(ir_,0,n_,a),first=period(ir_,0,half,i1),second=period(ir_,half,half,i2);
   if(!all.lag||!first.lag||!second.lag||all.strength<0.90||first.strength<0.90||second.strength<0.90)return {};
   const double bpm=3000.0/all.lag;
   q=Quality::Consistency;
   if(bpm<35||bpm>200||std::abs(3000.0/first.lag-bpm)>5.0||std::abs(3000.0/second.lag-bpm)>5.0||
      !peakTrain(ir_,n_,a,all.lag,bpm))return {};
   watchy::health::Estimate e;e.heartRateValid=true;e.bpm=uint16_t(std::lround(bpm));q=Quality::HeartIrOnly;
   return e;
  }
  // Dual-channel weak is only low relative perfusion, never high, flat or
  // failed contact/motion. Preserve strict R and background gates.
  if(!strict){if(!pairedWeak)return {};d.weakAttempt=true;}
  const double minCross=strict?0.60:0.85, minPeriod=strict?0.66:0.85, tolerance=strict?8.0:5.0;
  q=Quality::CrossCorrelation;
  if(cross(ir_,red_,0,n_,a,b)<minCross||cross(ir_,red_,0,half,i1,r1)<minCross||cross(ir_,red_,half,half,i2,r2)<minCross)return {};
  q=Quality::Period;const auto whole=period(ir_,0,n_,a),red=period(red_,0,n_,b);
  const auto p1=period(ir_,0,half,i1),p2=period(ir_,half,half,i2),rP1=period(red_,0,half,r1),rP2=period(red_,half,half,r2);
  const Period periods[]={whole,red,p1,p2,rP1,rP2};
  for(const auto& v:periods)if(!v.lag||v.strength<minPeriod)return {};
  const double bpm=3000.0/whole.lag,ratio=pr/pi;
  q=Quality::Consistency;if(bpm<35||bpm>200)return {};
  for(const auto& v:periods)if(std::abs(3000.0/v.lag-bpm)>tolerance)return {};
  if(std::abs((hr1/hi1)/ratio-1.0)>0.35||std::abs((hr2/hi2)/ratio-1.0)>0.35)return {};
  q=Quality::Ratio;if(!std::isfinite(ratio)||ratio<=0.0||(strict&&(ratio<0.1||ratio>5.0)))return {};
  watchy::health::Estimate e;e.heartRateValid=true;e.bpm=uint16_t(std::lround(bpm));
  if(strict){e.ratioValid=true;e.ratioMilli=uint16_t(std::lround(ratio*1000));q=Quality::Complete;}
  else q=Quality::HeartOnly; // No R, cache, background verification or SpO2.
  return e;
 }
private:
 uint32_t red_[Samples]{},ir_[Samples]{};size_t n_=0;
};
static_assert(sizeof(WristWindow)<4200,"bounded no-PSRAM sample window");
}}
