#pragma once
// Python D3 contiguous-contact selection, frozen D8B reference path.
// No fabricated PPG samples; original optical counts are read-only.

#include <algorithm>
#include <cmath>
#include <cstdint>
namespace lab { namespace d8blite {
enum class RawReason : uint8_t { Invalid, Contact, Shift, Short, Ready };
struct RawWindow {
  static constexpr int Capacity=700;
  float red[Capacity]{},ir[Capacity]{};
  const float* ax=nullptr;const float* ay=nullptr;const float* az=nullptr;
  // Reused sorting + in-place odd-padded SOS scratch, caller inputs immutable.
  float tmp[Capacity+30]{};
  void bandpass(float* buf,int count){
    constexpr float sos[2][5]={{.046530384195382822f,.093060768390765644f,.046530384195382822f,-1.3284242888154674f,.53138134346305432f},{1,-2,1,-1.918123184256139f,.92228025489939236f}};
    constexpr float zi[2][2]={{.87051848165809176f,-.44077227416310677f},{-.91704886585346423f,.91704886585346512f}};
    constexpr int pad=15;
    for(int k=0;k<pad;k++){tmp[k]=2*buf[0]-buf[pad-k];tmp[count+pad+k]=2*buf[count-1]-buf[count-2-k];}
    for(int k=0;k<count;k++)tmp[pad+k]=buf[k];
    for(int pass=0;pass<2;pass++){
      float start=tmp[0];
      for(int j=0;j<2;j++){float a=zi[j][0]*start,b=zi[j][1]*start;
       for(int k=0;k<count+2*pad;k++){float x=tmp[k],v=sos[j][0]*x+a;a=sos[j][1]*x-sos[j][3]*v+b;b=sos[j][2]*x-sos[j][4]*v;tmp[k]=v;}}
      std::reverse(tmp,tmp+count+2*pad);
    }
    std::copy(tmp+pad,tmp+pad+count,buf);
  }
  int offset=0,n=0;
  RawReason reason=RawReason::Invalid;
  // Production acquisition must establish time-contiguous, aligned pairs.
  // This standalone transform receives exactly those arrays.
  bool prepare(const float* r,const float* i,const float* x,const float* y,const float* z,int count,float fs) {
    offset=n=0;ax=ay=az=nullptr;reason=RawReason::Invalid;
    if(!r||!i||!x||!y||!z||count<300||count>Capacity||fs!=50.f)return false;
    const float* raw[]={r,i};
    for(int k=0;k<count;k++){
      if(!std::isfinite(r[k])||!std::isfinite(i[k])||!std::isfinite(x[k])||!std::isfinite(y[k])||!std::isfinite(z[k]))return false;
      if(r[k]<12000||i[k]<12000||r[k]>240000||i[k]>240000||
         std::abs(x[k])>4000||std::abs(y[k])>4000||std::abs(z[k])>4000){reason=RawReason::Contact;return false;}
    }
    const int parts=std::max(2,int(std::nearbyint(count/(fs*.5f))));
    float med[2][28]{},dc[2]{};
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
    for(int k=0;k<n;k++){red[k]=(r[offset+k]-dc[0])/dc[0]*100;ir[k]=(i[offset+k]-dc[1])/dc[1]*100;}
    // Late binding to input accelerometry; no copied/quantized axis arrays.
    ax=x+offset;ay=y+offset;az=z+offset;
    bandpass(red,n);bandpass(ir,n);
    for(int k=0;k<n;k++)if(!std::isfinite(red[k])||!std::isfinite(ir[k])){n=0;return false;}
    reason=RawReason::Ready;return true;
  }
};
}}
