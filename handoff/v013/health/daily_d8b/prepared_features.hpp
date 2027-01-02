#pragma once
// Frozen D5 preparatory features used by D8b. Only motion-corrected heart
// waveforms enter this stage; never use these features to calculate oxygen.
// Fixed 50 Hz and static bounded memory. The D5 peak graph and lobe density
// are not consumed by frozen D8b and are deliberately not prepared.
#include "bandpass.hpp"
#include "event_density.hpp"
#include <cstring>
namespace lab { namespace d8b {
class FeatureWorkspace {
 static constexpr int L=135, H=L/2, GF=97; // 2.7 s odd; .60..3 Hz step .025
 float optical[2][MaxN]{},z[MaxN]{},shifted[MaxN]{},strength[MaxN]{},tmp[MaxN]{};
 float xCorr[MaxN]{},yCorr[MaxN]{};
 double filterScratch[MaxN+30]{};
 static int idx(int k,int n){return std::max(0,std::min(n-1,k));}
 static int reflect(int k,int n){
  while(k<0||k>=n)k=k<0?-k-1:2*n-k-1;
  return k;
 }
 float median(const float*a,int n){
  std::copy(a,a+n,tmp);
  std::nth_element(tmp,tmp+n/2,tmp+n);
  return n%2?tmp[n/2]:(tmp[n/2]+*std::max_element(tmp,tmp+n/2))*.5f;
 }
 float mad(const float*a,int n){
  const float m=median(a,n);
  for(int k=0;k<n;k++)tmp[k]=std::abs(a[k]-m);
  std::nth_element(tmp,tmp+n/2,tmp+n);
  return 1.4826f*(n%2?tmp[n/2]:(tmp[n/2]+*std::max_element(tmp,tmp+n/2))*.5f);
 }
 void clipMad(const float*a,float*out,int n){
  float c=5*std::max(mad(a,n),1e-5f);
  for(int k=0;k<n;k++)out[k]=clip(a[k],-c,c);
 }
 void strengthOf(const float*a,int n){
  double s=0;for(int j=-H;j<=H;j++){double u=a[idx(j,n)];s+=u*u;}
  for(int k=0;k<n;k++){
   double p=std::sqrt(std::max(0.,s/L));strength[k]=float(p/(p+8));
   double l=a[idx(k-H,n)],r=a[idx(k+H+1,n)];s+=r*r-l*l;
  }
 }
 static void rollingCorr(const float*a,const float*b,float*out,int n){
  double sx=0,sy=0,sxx=0,syy=0,sxy=0;
  for(int j=-H;j<=H;j++){int k=idx(j,n);double u=a[k],v=b[k];sx+=u;sy+=v;sxx+=u*u;syy+=v*v;sxy+=u*v;}
  for(int k=0;k<n;k++){
   double mx=sx/L,my=sy/L,vx=std::max(sxx/L-mx*mx,1e-12),vy=std::max(syy/L-my*my,1e-12);
   out[k]=clip(float((sxy/L-mx*my)/std::sqrt(vx*vy)),-1,1);
   const int l=idx(k-H,n),r=idx(k+H+1,n);
   double a0=a[l],a1=a[r],b0=b[l],b1=b[r];sx+=a1-a0;sy+=b1-b0;sxx+=a1*a1-a0*a0;syy+=b1*b1-b0*b0;sxy+=a1*b1-a0*b0;
  }
 }
 void smoothGauss(float*a,int n){
  // scipy.ndimage.gaussian_filter1d(a,7.5,mode='reflect',truncate=4)
  double w[61],sum=0;
  for(int k=-30;k<=30;k++){double t=k/7.5;w[k+30]=std::exp(-.5*t*t);sum+=w[k+30];}
  for(int k=0;k<n;k++){double s=0;for(int j=-30;j<=30;j++)s+=a[reflect(k+j,n)]*w[j+30];tmp[k]=float(s/sum);}
  std::copy(tmp,tmp+n,a);
 }
 static float lagCorr(const float*a,int n,int lag){
  double ax=0,ay=0,xx=0,yy=0,xy=0;
  const int len=n-lag;
  for(int i=0;i<len;i++){double u=a[i],v=a[i+lag];ax+=u;ay+=v;xx+=u*u;yy+=v*v;xy+=u*v;}
  const double v1=std::max(0.,xx-ax*ax/len),v2=std::max(0.,yy-ay*ay/len);
  return clip(float((xy-ax*ay/len)/std::max(std::sqrt(v1*v2),1e-12)),-1,1);
 }
 void specAC(const float*red,const float*ir,int n){
  constexpr double pi=3.14159265358979323846;
  const float*in[2]={red,ir};
  double energy[2]={0,0},window=0;
  const double mid=(n-1)*.5,xx=double(n)*(n*n-1)/12;
  for(int c=0;c<2;c++){
   double sy=0,sxy=0;
   for(int i=0;i<n;i++){double a=in[c][i];sy+=a;sxy+=(i-mid)*a;energy[c]+=a*a;}
   const double mu=sy/n,slope=sxy/xx;
   for(int i=0;i<n;i++){
    double w=.5-.5*std::cos(2*pi*i/(n-1));optical[c][i]=float((in[c][i]-mu-slope*(i-mid))*w);
    if(c==0)window+=w;
   }
   energy[c]=std::max(energy[c]/n,1e-12);
  }
  double joint[GF]{};
  for(int j=0;j<GF;j++){
   const double f=.6+((.6+.025)-.6)*j,arg=-2*pi*f/50.,cs=std::cos(arg),sn=std::sin(arg);
   double re[2]={0,0},im[2]={0,0},a=1,b=0;
   for(int i=0;i<n;i++){
    for(int c=0;c<2;c++){re[c]+=optical[c][i]*a;im[c]+=optical[c][i]*b;}
    const double next=a*cs-b*sn;b=a*sn+b*cs;a=next;
   }
   for(int c=0;c<2;c++){re[c]*=2/window;im[c]*=2/window;}
   const double norm0=re[0]*re[0]+im[0]*im[0],norm1=re[1]*re[1]+im[1]*im[1];
   const double prod=std::sqrt(norm0*norm1);
   const double phase=(re[0]*re[1]+im[0]*im[1])/std::max(prod,1e-12);
   joint[j]=prod/(2*std::sqrt(energy[0]*energy[1]))*std::max(0.,phase);
  }
  for(int k=0;k<RateN;k++){
   const double period=60./(36.+k);
   double f=1./period,near=std::max(.075,50./n),mx=0;
   // Match NumPy arange and inverse-period calculation at exact bin edges.
   for(int j=0;j<GF;j++)if(std::abs(.6+((.6+.025)-.6)*j-f)<=near)mx=std::max(mx,joint[j]);
   spectrum[k]=float(mx);
   int lag=std::max(1,int(std::nearbyint(period*50.)));
   autocorrelation[k]=std::min(lagCorr(red,n,lag),lagCorr(ir,n,lag));
  }
 }
public:
 float motion[MaxN]{},morph[MaxN]{},spectrum[RateN]{},autocorrelation[RateN]{};
 bool prepare(const float*red,const float*ir,const float*x,const float*y,const float*zaxis,int n,float fs){
  if(!red||!ir||!x||!y||!zaxis||n<300||n>MaxN||fs!=50.f)return false;
  const float*axes[]={x,y,zaxis};
  for(int k=0;k<n;k++)if(!std::isfinite(red[k])||!std::isfinite(ir[k])||!std::isfinite(x[k])||!std::isfinite(y[k])||!std::isfinite(zaxis[k]))return false;
  clipMad(red,optical[0],n);clipMad(ir,optical[1],n);
  rollingCorr(optical[0],optical[1],morph,n);
  for(int k=0;k<n;k++){morph[k]=clip((morph[k]+.15f)/1.15f,.15f,1.f);motion[k]=0.f;}
  float med[3];for(int c=0;c<3;c++)med[c]=median(axes[c],n);
  for(int j=0;j<7;j++){
   for(int k=0;k<n;k++){
    if(j<3)z[k]=axes[j][k];
    else if(j==3)z[k]=float(std::sqrt(double(x[k])*x[k]+double(y[k])*y[k]+double(zaxis[k])*zaxis[k]));
    else{double a=double(axes[j-4][k])-med[j-4];z[k]=float(a*a/100);}
   }
   if(!bandpass(z,z,n,fs,filterScratch))return false;
   strengthOf(z,n);
   for(int lag=-4;lag<=4;lag+=4){
    for(int k=0;k<n;k++)shifted[k]=z[idx(k+lag,n)];
    clipMad(shifted,shifted,n);
    rollingCorr(optical[0],shifted,xCorr,n);rollingCorr(optical[1],shifted,yCorr,n);
    for(int k=0;k<n;k++)motion[k]=std::max(motion[k],std::sqrt(std::abs(xCorr[k])*std::abs(yCorr[k]))*strength[idx(k+lag,n)]);
   }
  }
  smoothGauss(morph,n);smoothGauss(motion,n);
  specAC(red,ir,n);
  return true;
 }
};
}}
