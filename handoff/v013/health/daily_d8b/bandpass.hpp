#pragma once
#include <cmath>
#include <algorithm>
namespace lab { namespace d8b {
// Frozen 50-sample/s scipy.signal.butter(2,[.48,4.5], btype=bandpass).
// sosfiltfilt default odd extension, padlen=15, steady-state initial conditions.
// Scratch requires n+30 doubles; input/output may alias.
inline bool bandpass(const float* input,float* output,int n,float fs,double* scratch) {
 if(!input||!output||!scratch||n<16||n>1024||fs!=50.f)return false;
 constexpr double s[2][5]={{0.046530384195382822,0.093060768390765644,0.046530384195382822,-1.3284242888154674,0.53138134346305432},{1,-2,1,-1.918123184256139,0.92228025489939236}};
 constexpr double zi0=(s[0][0]+s[0][1]+s[0][2])/(1+s[0][3]+s[0][4])-s[0][0];
 constexpr double zi1=s[0][2]-s[0][4]*(zi0+s[0][0]);
 constexpr double zi2=-(zi0+s[0][0]);
 constexpr double zi3=-zi2;
 constexpr double zi[2][2]={{zi0,zi1},{zi2,zi3}};
 for(int k=0;k<n;k++)if(!std::isfinite(input[k]))return false;
 for(int k=0;k<15;k++){scratch[k]=2.0*input[0]-input[15-k];scratch[n+15+k]=2.0*input[n-1]-input[n-2-k];}
 for(int k=0;k<n;k++)scratch[15+k]=input[k];
 const int len=n+30;
 for(int pass=0;pass<2;pass++){
  const double start=scratch[0];
  for(int j=0;j<2;j++){
   double z0=zi[j][0]*start,z1=zi[j][1]*start;
   for(int k=0;k<len;k++){double x=scratch[k],y=s[j][0]*x+z0;z0=s[j][1]*x-s[j][3]*y+z1;z1=s[j][2]*x-s[j][4]*y;scratch[k]=y;}
  }
  std::reverse(scratch,scratch+len);
 }
 for(int k=0;k<n;k++){output[k]=float(scratch[15+k]);if(!std::isfinite(output[k]))return false;}
 return true;
}
}}
