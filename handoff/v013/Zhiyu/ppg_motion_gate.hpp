#pragma once
#include "health.hpp"
#include <cstdint>
#include <cstdlib>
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
}}
