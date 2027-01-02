#pragma once
// D8B-lite research: fixed 50 effective pairs/s, at most 14 s. 32-bit
// arithmetic for all hot loops, and no heap. The same reliability equations,
// feature set, motion lags, and optical spectrum as frozen D5 are retained;
// duplicates in the optical autocorrelation lag grid are computed only once.
// Motion-corrected copies are used ONLY for HR research, not optical R.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
namespace lab { namespace d8blite {
constexpr int FeatureMaxN=700, FeatureRateN=145;
class FeatureWorkspace {
 static constexpr int L=135,H=67,GF=97,Pad=15;
 static constexpr float pi=3.14159265358979323846f;
 float a_[FeatureMaxN+30]{},b_[FeatureMaxN+30]{};
 static int clampIndex(int i,int n){return std::max(0,std::min(n-1,i));}
 static int reflectIndex(int i,int n){return i<0?-i-1:(i>=n?2*n-i-1:i);}
 static float clip(float x,float a=0,float b=1){return std::max(a,std::min(b,x));}
 static float bound(float x,float l){return clip(x,-l,l);}
 static float median(float *p,int n){
  std::nth_element(p,p+n/2,p+n);
  return n%2?p[n/2]:(p[n/2]+*std::max_element(p,p+n/2))*.5f;
 }
 float medianCopy(const float*p,int n){std::copy(p,p+n,b_);return median(b_,n);}
 float madLimit(const float*p,int n,int lag=0){
  for(int i=0;i<n;i++)b_[i]=p[clampIndex(i+lag,n)];
  float m=median(b_,n);
  for(int i=0;i<n;i++)b_[i]=std::abs(p[clampIndex(i+lag,n)]-m);
  return 5.f*std::max(1.4826f*median(b_,n),1e-5f);
 }
 static void bandpass(float*buf,int n){
  constexpr float sos[2][5]={{.046530384195382822f,.093060768390765644f,.046530384195382822f,-1.3284242888154674f,.53138134346305432f},{1.f,-2.f,1.f,-1.918123184256139f,.92228025489939236f}};
  constexpr float zi[2][2]={{.87051848165809176f,-.44077227416310677f},{-.91704886585346423f,.91704886585346512f}};
  float*src=buf+Pad;
  for(int k=0;k<Pad;k++){buf[k]=2*src[0]-src[Pad-k];src[n+k]=2*src[n-1]-src[n-2-k];}
  for(int pass=0;pass<2;pass++){
   const float start=buf[0];
   for(int j=0;j<2;j++){
    float z0=zi[j][0]*start,z1=zi[j][1]*start;
    for(int i=0;i<n+2*Pad;i++){float x=buf[i],v=sos[j][0]*x+z0;z0=sos[j][1]*x-sos[j][3]*v+z1;z1=sos[j][2]*x-sos[j][4]*v;buf[i]=v;}
   }
   std::reverse(buf,buf+n+2*Pad);
  }
 }
 struct Corr{
  float sx=0,sy=0,sxx=0,syy=0,sxy=0;
  void add(float x,float y){sx+=x;sy+=y;sxx+=x*x;syy+=y*y;sxy+=x*y;}
  void update(float u,float v,float x,float y){
   sx+=x-u;sy+=y-v;sxx+=x*x-u*u;syy+=y*y-v*v;sxy+=x*y-u*v;
  }
  float value(int count)const{
   const float inv=1.f/count,mx=sx*inv,my=sy*inv;
   const float vx=std::max(sxx*inv-mx*mx,1e-12f),vy=std::max(syy*inv-my*my,1e-12f);
   return clip((sxy*inv-mx*my)/std::sqrt(vx*vy),-1,1);
  }
  float lagValue(int count)const{
   const float xx=std::max(0.f,sxx-sx*sx/count),yy=std::max(0.f,syy-sy*sy/count);
   return clip((sxy-sx*sy/count)/std::max(std::sqrt(xx*yy),1e-12f),-1,1);
  }
 };
 void correlateOptical(const float*red,const float*ir,int n,float rc,float ic){
  Corr c;
  for(int j=-H;j<=H;j++){int k=clampIndex(j,n);c.add(bound(red[k],rc),bound(ir[k],ic));}
  for(int k=0;k<n;k++){
   morph[k]=clip((c.value(L)+.15f)/1.15f,.15f,1.f);
   int l=clampIndex(k-H,n),r=clampIndex(k+H+1,n);
   c.update(bound(red[l],rc),bound(ir[l],ic),bound(red[r],rc),bound(ir[r],ic));
  }
 }
 void correlateMotion(const float*red,const float*ir,float*filtered,int n,float rc,float ic,int lag){
  float zlim=madLimit(filtered,n,lag);
  Corr c0,c1;
  for(int j=-H;j<=H;j++){
   int k=clampIndex(j,n),h=clampIndex(k+lag,n);
   float z=bound(filtered[h],zlim);c0.add(bound(red[k],rc),z);c1.add(bound(ir[k],ic),z);
  }
  int current=clampIndex(lag,n);
  float power=0;
  for(int j=-H;j<=H;j++){float z=filtered[clampIndex(current+j,n)];power+=z*z;}
  for(int k=0;k<n;k++){
   const float p=std::sqrt(std::max(power/L,0.f));
   float c=std::sqrt(std::abs(c0.value(L))*std::abs(c1.value(L)))*p/(p+8.f);
   motion[k]=std::max(motion[k],c);
   const int l=clampIndex(k-H,n),r=clampIndex(k+H+1,n);
   const float zl=bound(filtered[clampIndex(l+lag,n)],zlim),zr=bound(filtered[clampIndex(r+lag,n)],zlim);
   c0.update(bound(red[l],rc),zl,bound(red[r],rc),zr);
   c1.update(bound(ir[l],ic),zl,bound(ir[r],ic),zr);
   int next=clampIndex(k+1+lag,n);
   if(next!=current){
    float u=filtered[clampIndex(current-H,n)],v=filtered[clampIndex(current+H+1,n)];
    power+=v*v-u*u;current=next;
   }
  }
 }
 void smooth(float*values,int n){
  // Same symmetric sigma=7.5, radius=30 Gaussian kernel as frozen D5.
  float w[31],sum=1.f;w[0]=1.f;
  for(int j=1;j<=30;j++){float t=j/7.5f;w[j]=std::exp(-.5f*t*t);sum+=2*w[j];}
  for(int j=0;j<=30;j++)w[j]/=sum;
  for(int k=0;k<n;k++){
   float v=values[k]*w[0];
   for(int j=1;j<=30;j++)v+=(values[reflectIndex(k-j,n)]+values[reflectIndex(k+j,n)])*w[j];
   b_[k]=v;
  }
  std::copy(b_,b_+n,values);
 }
 void spectrumAc(const float*red,const float*ir,int n){
  const float mid=(n-1)*.5f,xx=float(n)*(n*n-1)/12.f;
  const float*in[2]={red,ir};float*out[2]={a_,b_};
  float energy[2]{},wSum=0;
  for(int c=0;c<2;c++){
   float s=0,sxy=0;
   for(int k=0;k<n;k++){float v=in[c][k];s+=v;sxy+=(k-mid)*v;energy[c]+=v*v;}
   float mu=s/n,slope=sxy/xx;
   energy[c]=std::max(energy[c]/n,1e-12f);
   for(int k=0;k<n;k++){float w=.5f-.5f*std::cos(2*pi*k/(n-1));out[c][k]=w*(in[c][k]-mu-slope*(k-mid));if(c==0)wSum+=w;}
  }
  float joint[GF]{};
  for(int j=0;j<GF;j++){
   const float arg=-2*pi*(.6f+.025f*j)/50.f,cs=std::cos(arg),sn=std::sin(arg);
   // Goertzel evaluates exactly the same DTFT frequency. Shared terminal
   // phase cancels in channel agreement, cutting the spectral inner loop
   // from eight multiplies to two per sample.
   float s0=0,t0=0,s1=0,t1=0;const float coeff=2*cs;
   for(int k=0;k<n;k++){float u0=a_[k]+coeff*s0-t0,u1=b_[k]+coeff*s1-t1;t0=s0;s0=u0;t1=s1;s1=u1;}
   float m=2/wSum;
   const float re0=(s0-cs*t0)*m,im0=sn*t0*m,re1=(s1-cs*t1)*m,im1=sn*t1*m;
   const float prod=std::sqrt((re0*re0+im0*im0)*(re1*re1+im1*im1));
   const float phase=(re0*re1+im0*im1)/std::max(prod,1e-12f);
   joint[j]=prod*std::max(0.f,phase)/(2*std::sqrt(energy[0]*energy[1]));
  }
  // The lag grid is nonincreasing. Maintain four marginal sums/square
  // sums from whole-window totals; only the lag-dependent cross-products
  // need another pass when lag changes.
  Corr marginal[2];
  for(int j=0;j<n;j++){marginal[0].add(red[j],red[j]);marginal[1].add(ir[j],ir[j]);}
  int prevLag=0;float ac=0;
  for(int k=0;k<FeatureRateN;k++){
   // These inexpensive comparisons alone retain double precision to avoid
   // changing the exact NumPy arange/inverse-period bin-edge inclusions.
   double T=60./(36.+k),freq=1./T,near=std::max(.075,50./n);float mx=0;
   for(int j=0;j<GF;j++)if(std::abs(.6+((.6+.025)-.6)*j-freq)<=near)mx=std::max(mx,joint[j]);
   spectrum[k]=mx;
   const int lag=std::max(1,int(std::nearbyint(T*50.)));
   if(lag!=prevLag){
    const int len=n-lag;
    for(int c=0;c<2;c++){
     auto&m=marginal[c];const float*p=in[c];
     if(lag>prevLag){
      for(int j=prevLag;j<lag;j++){float u=p[n-1-j],v=p[j];m.sx-=u;m.sy-=v;m.sxx-=u*u;m.syy-=v*v;}
     }else{
      for(int j=lag;j<prevLag;j++){float u=p[n-1-j],v=p[j];m.sx+=u;m.sy+=v;m.sxx+=u*u;m.syy+=v*v;}
     }
     m.sxy=0;
     for(int j=0;j<len;j++)m.sxy+=p[j]*p[j+lag];
    }
    ac=std::min(marginal[0].lagValue(len),marginal[1].lagValue(len));prevLag=lag;
   }
   autocorrelation[k]=ac;
  }
 }
public:
 float motion[FeatureMaxN]{},morph[FeatureMaxN]{},spectrum[FeatureRateN]{},autocorrelation[FeatureRateN]{};
 static constexpr size_t ScratchBytes=sizeof(a_)+sizeof(b_);
 bool prepare(const float*red,const float*ir,const float*x,const float*y,const float*z,int n,float fs){
  if(!red||!ir||!x||!y||!z||n<300||n>FeatureMaxN||fs!=50.f)return false;
  for(int k=0;k<n;k++)if(!std::isfinite(red[k])||!std::isfinite(ir[k])||!std::isfinite(x[k])||!std::isfinite(y[k])||!std::isfinite(z[k]))return false;
  const float rc=madLimit(red,n),ic=madLimit(ir,n);
  correlateOptical(red,ir,n,rc,ic);std::fill(motion,motion+n,0.f);
  const float*axis[]={x,y,z};
  float med[3];for(int j=0;j<3;j++)med[j]=medianCopy(axis[j],n);
  for(int feature=0;feature<7;feature++){
   // Centre each feature before bandpass. This is mathematically neutral for
   // bandpass, and prevents float32 loss when filtering large DC components.
   float*filtered=a_+Pad;
   for(int k=0;k<n;k++){
    if(feature<3)filtered[k]=axis[feature][k]-med[feature];
    else if(feature==3)filtered[k]=std::sqrt(x[k]*x[k]+y[k]*y[k]+z[k]*z[k]);
    else{float d=axis[feature-4][k]-med[feature-4];filtered[k]=d*d/100.f;}
   }
   if(feature>=3){float m=medianCopy(filtered,n);for(int k=0;k<n;k++)filtered[k]-=m;}
   bandpass(a_,n);
   for(int lag=-4;lag<=4;lag+=4)correlateMotion(red,ir,filtered,n,rc,ic,lag);
  }
  smooth(motion,n);smooth(morph,n);
  spectrumAc(red,ir,n);
  for(int k=0;k<n;k++)if(!std::isfinite(motion[k])||!std::isfinite(morph[k]))return false;
  for(int k=0;k<FeatureRateN;k++)if(!std::isfinite(spectrum[k])||!std::isfinite(autocorrelation[k]))return false;
  return true;
 }
};
}}
