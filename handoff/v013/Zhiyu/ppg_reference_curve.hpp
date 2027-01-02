#pragma once
#include <cmath>
#include <cstdint>
// Shared engineering conversion. The small fingertip comparison determines
// only an intercept adjustment to the merchant curve; not a medical calibration.
// Wrist uses the same numeric reference but remains uncalibrated.
namespace lab { namespace spo2ref {
constexpr uint16_t ReferenceMinMilli=406,ReferenceMaxMilli=440;
// Only the reported milliratio is used: the engineering fit was made to those
// quantized values. No percentage outside the actual comparison interval.
inline uint8_t referencePercentMilli(uint16_t rMilli){
 if(rMilli<ReferenceMinMilli||rMilli>ReferenceMaxMilli)return 0;
 const double r=rMilli/1000.;
 const double q=1.5958*r*r-34.6597*r+110.7421;
 return std::isfinite(q)&&q>=70&&q<=100?uint8_t(std::lround(q)):0;
}
}} // namespace lab::spo2ref
