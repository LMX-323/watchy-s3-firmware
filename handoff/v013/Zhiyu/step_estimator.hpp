#pragma once
#include <stdint.h>
#include <math.h>
extern "C" {
#include "aos_step_detect.h"
}
namespace lab {
// Watch206 periodicity gate adapted to BMA422 raw signed mg. The initial
// qualification is unchanged; confirmed gait uses slightly shorter smoothing.
class StepEstimator {
 aos_step_detect_t native_{};
 bool have_=false,adaptive_=false;uint32_t last_=0;
public:
 StepEstimator(){reset();}
 const aos_step_stats_t& stats()const{return native_.stats;}
 unsigned pending()const{return native_.pending;}
 bool experimental()const{return adaptive_;}
 void selectExperimental(bool v){adaptive_=v;reset();}
 void reset(){have_=false;aos_step_detect_init_profile(&native_,adaptive_);}
 unsigned sample(uint32_t now,int16_t x,int16_t y,int16_t z){
  if(have_&&uint32_t(now-last_)<25)return 0;
  const float mag=sqrtf(float(x)*x+float(y)*y+float(z)*z)/1000.f;
  if(mag<0.3f||mag>3.5f){reset();return 0;}
  have_=true;last_=now;return unsigned(aos_step_detect_feed(&native_,now,mag));
 }
};
}
