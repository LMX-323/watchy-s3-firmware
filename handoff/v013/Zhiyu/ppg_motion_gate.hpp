#pragma once
#include "health.hpp"
#include <cstdint>
#include <cstdlib>
#include <cmath>
#include <algorithm>
namespace lab { namespace ppg {
// Physical PPG gate: exact original MotionGate limits and reseeding semantics,
// with a reason code. No sensor or timer ownership here. Host differential
// tests compare against the untouched portable MotionGate.
enum class MotionIssue:uint8_t{None,Implausible,Clock,Interval,Magnitude,Delta};
class MotionGate {
 uint64_t last_=0;int16_t x_=0,y_=0,z_=0;uint8_t stable_=0;bool seen_=false;
 MotionIssue issue_=MotionIssue::None;
public:
 void reset(){last_=0;x_=y_=z_=0;stable_=0;seen_=false;issue_=MotionIssue::None;}
 bool update(const watchy::health::AccelSample&s){
  const int x=s.xMg,y=s.yMg,z=s.zMg;
  MotionIssue r=MotionIssue::None;
  if(std::abs(x)>4000||std::abs(y)>4000||std::abs(z)>4000)r=MotionIssue::Implausible;
  else if(seen_&&s.atMs<=last_)r=MotionIssue::Clock;
  else if(seen_&&s.atMs-last_>60)r=MotionIssue::Interval;
  if(r!=MotionIssue::None){reset();issue_=r;return false;}
  const int32_t m2=int32_t(x)*x+int32_t(y)*y+int32_t(z)*z;
  if(m2<850*850||m2>1150*1150)r=MotionIssue::Magnitude;
  else if(seen_&&(std::abs(x-int(x_))+std::abs(y-int(y_))+std::abs(z-int(z_)))>90)r=MotionIssue::Delta;
  stable_=r==MotionIssue::None?uint8_t(stable_<10?stable_+1:10):0;
  last_=s.atMs;x_=s.xMg;y_=s.yMg;z_=s.zMg;seen_=true;issue_=r;
  return r==MotionIssue::None;
 }
 bool stableAt(uint64_t t)const{
  return seen_&&stable_>=5&&((t>=last_&&t-last_<=80)||(last_>t&&last_-t<=20));
 }
 MotionIssue issue()const{return issue_;}
};

// Background-only refinement, in addition to the unchanged MotionGate.
// A few isolated low-magnitude changes may be tolerable, but sustained
// jitter, larger impulses or wrist reorientation invalidate the window.
class WristStillness {
 unsigned count_=0,minor_=0,streak_=0;bool failed_=false;
public:
 void reset(){count_=minor_=streak_=0;failed_=false;}
 void add(unsigned delta,unsigned anchor){
  ++count_;
  if(delta>60||anchor>75)failed_=true;
  if(delta>25){++minor_;if(++streak_>=3)failed_=true;}else streak_=0;
  if(count_>=25&&minor_*20>count_+40)failed_=true;
 }
 bool failed()const{return failed_;}
 bool eligible()const{return !failed_&&count_>=100&&minor_*20<=count_;}
};
// Additional bounded motion evidence for ONLY the new low-range profile.
// Raw axes stay in RAM; no new motion reads or wakeups. The original
// MotionGate continues to reject implausible magnitude, gaps and delta >90.
class Low4kMotion {
 struct Point{uint16_t t;int16_t xyz[3];};
 static constexpr unsigned Capacity=512;
 Point points_[Capacity]{};
 unsigned n_=0,minor_=0,streak_=0,maxStreak_=0,maxDelta_=0,maxAnchor_=0;bool overflow_=false;
 double motionAt(unsigned first,unsigned last,double bpm)const{
  if(last-first<40)return 1e9;
  const double t0=points_[first].t,span=points_[last-1].t-t0;
  if(span<1000)return 1e9;
  double maximum=0;
  for(unsigned axis=0;axis<3;++axis){
   double st=0,sx=0,stt=0,stx=0;
   for(unsigned j=first;j<last;++j){const double t=points_[j].t-t0,x=points_[j].xyz[axis];st+=t;sx+=x;stt+=t*t;stx+=t*x;}
   const double n=last-first,den=n*stt-st*st;if(den<=0)return 1e9;
   const double slope=(n*stx-st*sx)/den,mean=(sx-slope*st)/n;
   double re=0,im=0,sw=0;
   for(unsigned j=first;j<last;++j){const double t=points_[j].t-t0,w=.5-.5*std::cos(6.283185307179586*t/span),phase=6.283185307179586*bpm*t/60000.;const double v=w*(points_[j].xyz[axis]-mean-slope*t);sw+=w;re+=v*std::cos(phase);im+=v*std::sin(phase);}
   if(sw<=0)return 1e9;
   maximum=std::max(maximum,2*std::hypot(re,im)/sw);
  }
  return maximum;
 }
public:
 void reset(){n_=minor_=streak_=maxStreak_=maxDelta_=maxAnchor_=0;overflow_=false;}
 void add(unsigned delta,unsigned anchor,uint32_t at,int16_t x,int16_t y,int16_t z){
  if(n_>=Capacity||at>65535||(n_&&at<=points_[n_-1].t)){overflow_=true;return;}
  points_[n_++]={uint16_t(at),{x,y,z}};
  maxDelta_=std::max(maxDelta_,delta);maxAnchor_=std::max(maxAnchor_,anchor);
  if(delta>25){++minor_;maxStreak_=std::max(maxStreak_,++streak_);}else streak_=0;
 }
 bool failed(bool wrist)const{return overflow_||maxDelta_>(wrist?90u:60u)||maxAnchor_>(wrist?160u:75u)||maxStreak_>(wrist?8u:3u)||(n_>=100&&minor_*(wrist?5u:12u)>n_+40u);}
 bool eligible(bool wrist)const{return n_>=100&&!failed(wrist)&&minor_*(wrist?5u:12u)<=n_;}
 bool independent(double bpm,bool wrist)const{
  if(!eligible(wrist)||!std::isfinite(bpm)||bpm<40||bpm>200)return false;
  // Reject acceleration oscillation at the optical candidate frequency.
  // Whole and both half windows, including actual irregular BMA times.
  const unsigned half=n_/2;
  return motionAt(0,n_,bpm)<4.0&&motionAt(0,half,bpm)<7.0&&motionAt(half,n_,bpm)<7.0;
 }
};
}}
