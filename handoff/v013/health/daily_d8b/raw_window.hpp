#pragma once
// Python D3 contiguous-contact selection, frozen D8B reference path.
// No fabricated PPG samples; original optical counts are read-only.
#include "bandpass.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace lab { namespace d8b {
enum class RawReason : uint8_t { Invalid, Contact, Shift, Short, Ready };
struct RawWindow {
  static constexpr int Capacity=700;
  float red[Capacity]{},ir[Capacity]{},ax[Capacity]{},ay[Capacity]{},az[Capacity]{};
  int offset=0,n=0;
  RawReason reason=RawReason::Invalid;
  // Production acquisition must establish time-contiguous, aligned pairs.
  // This standalone transform receives exactly those arrays.
  bool prepare(const float* r,const float* i,const float* x,const float* y,const float* z,int count,float fs) {
    offset=n=0;reason=RawReason::Invalid;
    if(!r||!i||!x||!y||!z||count<300||count>Capacity||fs!=50.f)return false;
    const float* raw[]={r,i};
    for(int k=0;k<count;k++){
      if(!std::isfinite(r[k])||!std::isfinite(i[k])||!std::isfinite(x[k])||!std::isfinite(y[k])||!std::isfinite(z[k]))return false;
      if(r[k]<12000||i[k]<12000||r[k]>240000||i[k]>240000||
         std::abs(x[k])>4000||std::abs(y[k])>4000||std::abs(z[k])>4000){reason=RawReason::Contact;return false;}
    }
    const int parts=std::max(2,int(std::nearbyint(count/(fs*.5f))));
    float med[2][28]{},dc[2]{},tmp[Capacity]{};
    int begin[29]{};
    auto median=[&](const float* a,int start,int end){
      const int len=end-start;std::copy(a+start,a+end,tmp);
      std::sort(tmp,tmp+len);return (tmp[(len-1)/2]+tmp[len/2])*.5f;
    };
    for(int j=0;j<parts;j++)begin[j+1]=begin[j]+count/parts+(j<count%parts);
    for(int c=0;c<2;c++){
      dc[c]=median(raw[c],0,count);
      for(int j=0;j<parts;j++)med[c][j]=median(raw[c],begin[j],begin[j+1]);
      auto mm=std::minmax_element(med[c],med[c]+parts);
      if((*mm.second-*mm.first)/dc[c]>.07f){reason=RawReason::Shift;return false;}
    }
    // Frozen D3 excludes the two blocks bordering each abrupt shift,
    // then selects the longest contiguous region by length, earliest on tie.
    int lo=0,bestLo=0,bestHi=0;bool jump=false;
    auto add=[&](int end){if(end-lo>bestHi-bestLo){bestLo=lo;bestHi=end;}};
    for(int j=0;j+1<parts;j++){
      if(std::abs(med[0][j+1]-med[0][j])/dc[0]>.015f||
         std::abs(med[1][j+1]-med[1][j])/dc[1]>.015f){
        jump=true;add(begin[j]);lo=std::max(lo,begin[j+2]);
      }
    }
    if(jump){add(count);}else{bestLo=0;bestHi=count;}
    if(bestHi-bestLo<300){reason=RawReason::Short;return false;}
    offset=bestLo;n=bestHi-bestLo;
    dc[0]=median(r,bestLo,bestHi);dc[1]=median(i,bestLo,bestHi);
    for(int k=0;k<n;k++){red[k]=float((double(r[offset+k])/dc[0]-1)*100);ir[k]=float((double(i[offset+k])/dc[1]-1)*100);ax[k]=x[offset+k];ay[k]=y[offset+k];az[k]=z[offset+k];}
    // Use double scratch for scipy-compatible forward/backward SOS state.
    double scratch[Capacity+30]{};
    if(!bandpass(red,red,n,fs,scratch)||!bandpass(ir,ir,n,fs,scratch)){n=0;return false;}
    reason=RawReason::Ready;return true;
  }
};
}}
