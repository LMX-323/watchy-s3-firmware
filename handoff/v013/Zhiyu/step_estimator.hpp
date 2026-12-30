#pragma once
#include <stdint.h>
#include <math.h>
extern "C" {
#include "aos_step_detect.h"
}
namespace lab {
// Actual Watch206 periodicity gate, same algorithm from the pinned public
// branch, adapted only at the input boundary (signed mg to scalar g).
class StepEstimator {
 aos_step_detect_t native_{};
 bool have_=false;uint32_t last_=0;
public:
 StepEstimator(){reset();}
 void reset(){have_=false;aos_step_detect_init(&native_);}
 unsigned sample(uint32_t now,int16_t x,int16_t y,int16_t z){
  if(have_&&uint32_t(now-last_)<25)return 0;
  const float mag=sqrtf(float(x)*x+float(y)*y+float(z)*z)/1000.f;
  if(mag<0.3f||mag>3.5f){reset();return 0;}
  have_=true;last_=now;return unsigned(aos_step_detect_feed(&native_,now,mag));
 }
};
}
