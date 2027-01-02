#pragma once
// Memory-compressed float32 frozen D8b event-density stage (research only).
// Input must be the output of validated contiguous-window, motion-corrected
// HR-only preprocessing. This does not implement that preprocessing and must
// not be called on raw ADC values. No firmware activation or SpO2 pipeline.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace lab { namespace d8blite {
constexpr int MaxN=700, MaxEvents=60, RateN=145;
constexpr float Threshold=.78f;
struct Input {
 const float *red,*ir,*motion,*morph,*spectrum,*autocorrelation;
 int n; float fs;
};
enum class Reason { Invalid, FewEvents, Insufficient, Range, Confidence, Accepted };
struct Result {
 Reason reason=Reason::Invalid; int bpm=0,events=0;
 float statistical=0,global=0,effective=0,count=0,quality=0,concordance=0;
};
struct Event {
 int k; float opt,cc,balance,amp,repeat,shoulder,w,ct,q;
};
inline float clip(float x,float a=0,float b=1){return std::max(a,std::min(b,x));}
class Workspace {
 // Bounded lite event stage: 700 samples, reusable waveform/exposure buffer,
 // no separate activity array, compact events and symmetric repeat scoring.
 float env[2][MaxN]{},smooth[MaxN]{},tmp[MaxN]{};
 bool keep[MaxN]{};
 Event e[MaxEvents]{};
 static float activity(float a,float b){return std::sqrt(a*b);}
 static int rnd(float x){return int(std::nearbyint(x));}
 static int idx(int i,int n){return std::max(0,std::min(n-1,i));}
 static bool finite(float x){return std::isfinite(x);}
 float quant(int n,float p) {
  std::sort(tmp,tmp+n);float a=(n-1)*p;int l=int(a),h=std::min(l+1,n-1);
  return tmp[l]+(tmp[h]-tmp[l])*(a-l);
 }
 float mad(const float* a,int n){
  std::copy(a,a+n,tmp);float m=quant(n,.5f);
  for(int i=0;i<n;i++)tmp[i]=std::abs(a[i]-m);
  return 1.4826f*quant(n,.5f);
 }
 static float corr(const float* x,const float*y,int n){
  float a=0,b=0;for(int i=0;i<n;i++){a+=x[i];b+=y[i];}
  a/=n;b/=n;float xx=0,yy=0,xy=0;
  for(int i=0;i<n;i++){float u=x[i]-a,v=y[i]-b;xx+=u*u;yy+=v*v;xy+=u*v;}
  return float(xy/std::max(std::sqrt(xx*yy),1e-12f));
 }
 static float minRange(const float*x,int a,int b){return *std::min_element(x+a,x+b+1);}
 static float maxRange(const float*x,int a,int b){return *std::max_element(x+a,x+b+1);}
 float prom(int k,int n){
  int a=k,b=k;
  while(a>0&&smooth[a-1]<=smooth[k])--a;
  while(b+1<n&&smooth[b+1]<=smooth[k])++b;
  return smooth[k]-std::max(minRange(smooth,a,k),minRange(smooth,k,b));
 }
public:
 Result evaluate(const Input&f){
  Result r{};int n=f.n;float fs=f.fs;
  if(n<300||n>MaxN||!finite(fs)||fs<47||fs>53||!f.red||!f.ir||!f.motion||!f.morph||!f.spectrum||!f.autocorrelation)return r;
  const float* channels[]={f.red,f.ir};
  for(int i=0;i<n;i++)if(!finite(f.red[i])||!finite(f.ir[i])||!finite(f.motion[i])||!finite(f.morph[i])||f.motion[i]<0||f.motion[i]>1||f.morph[i]<0||f.morph[i]>1)return r;
  for(int i=0;i<RateN;i++)if(!finite(f.spectrum[i])||!finite(f.autocorrelation[i])||f.spectrum[i]<0||std::abs(f.autocorrelation[i])>1.001f)return r;
  const int win=std::max(15,rnd(2.3f*fs)|1),half=win/2;
  for(int c=0;c<2;c++)for(int k=0;k<n;k++){
   for(int j=0;j<win;j++)tmp[j]=std::abs(channels[c][idx(k+j-half,n)]);
   std::nth_element(tmp,tmp+half,tmp+win);env[c][k]=std::max(tmp[half],.0015f);
  }
  for(int k=0;k<n;k++)tmp[k]=.5f*(f.red[k]/env[0][k]+f.ir[k]/env[1][k]);
  // Savitzky-Golay 5/2, only interior peaks are eligible.
  for(int k=0;k<n;k++)smooth[k]=(-3*tmp[idx(k-2,n)]+12*tmp[idx(k-1,n)]+17*tmp[k]+12*tmp[idx(k+1,n)]-3*tmp[idx(k+2,n)])/35;
  // scipy's edge mode='interp': fit quadratic to first/last 5 values.
  smooth[0]=(31*tmp[0]+9*tmp[1]-3*tmp[2]-5*tmp[3]+3*tmp[4])/35;
  smooth[1]=(9*tmp[0]+13*tmp[1]+12*tmp[2]+6*tmp[3]-5*tmp[4])/35;
  smooth[n-1]=(31*tmp[n-1]+9*tmp[n-2]-3*tmp[n-3]-5*tmp[n-4]+3*tmp[n-5])/35;
  smooth[n-2]=(9*tmp[n-1]+13*tmp[n-2]+12*tmp[n-3]+6*tmp[n-4]-5*tmp[n-5])/35;
  int pc=0;std::fill(keep,keep+n,false);
  for(int k=1;k<n-1;k++)if(smooth[k]>smooth[k-1]){
    int p=k;while(p+1<n&&smooth[p+1]==smooth[k])++p;
    if(p+1<n&&smooth[p]>smooth[p+1]&&smooth[k]>=.15f){int mid=(p+k)/2;tmp[pc++]=float(mid);keep[mid]=true;}
    k=p;
  }
  std::sort(tmp,tmp+pc,[&](int a,int b){return smooth[a]==smooth[b]?a>b:smooth[a]>smooth[b];});
  int distance=rnd(.245f*fs);
  for(int i=0;i<pc;i++)if(keep[int(tmp[i])])for(int j=i+1;j<pc;j++)if(std::abs(int(tmp[i])-int(tmp[j]))<distance)keep[int(tmp[j])]=false;
  const int h=rnd(.18f*fs);int ne=0;
  for(int k=h;k+h<n;k++)if(keep[k]&&prom(k,n)>=.30f){
   float c=corr(f.red+k-h,f.ir+k-h,2*h+1);if(c<-.10f)continue;
   float amp[2],nr[2];
   for(int ch=0;ch<2;ch++){
    auto a=channels[ch];amp[ch]=std::max(0.f,maxRange(a,k-3,k+3)-std::max(minRange(a,k-h,k),minRange(a,k,k+h)));
    nr[ch]=amp[ch]/env[ch][k];
   }
   if(std::min(amp[0],amp[1])<.0012f)continue;
   if(ne>=MaxEvents)return r;
   float bal=std::sqrt(std::min(nr[0],nr[1])/std::max(1e-12f,std::max(nr[0],nr[1])));
   float base=std::max(minRange(smooth,k-h,k),minRange(smooth,k,k+h)),level=base+.5f*std::max(smooth[k]-base,1e-9f);
   int width=0;for(int j=k-h;j<=k+h;j++)width+=smooth[j]>=level;
   float pen=clip(width/fs/.10f,.2f,1.f);
   e[ne++]={k,(.35f+.65f*clip(c))*(.45f+.55f*bal)*(.65f+.35f*pen),c,bal,std::sqrt(amp[0]*amp[1]),0,1,0,0,0};
  }
  r.events=ne;if(ne<4){r.reason=Reason::FewEvents;return r;}
  const int plen=2*h+1;
  // Scratch is free after peak extraction; use it for 420 float patch statistics.
  auto mean=tmp;auto inv=tmp+2*MaxEvents;auto tops=tmp+4*MaxEvents;
  // Each patch normalization is computed once; recurrence uses symmetric
  // raw centered dot products, preserving the frozen shape definition.
  for(int i=0;i<ne;i++){
   for(int t=0;t<3;t++)tops[3*i+t]=0;
   for(int c=0;c<2;c++){
    const auto a=channels[c]+e[i].k-h;
    float m=0;for(int k=0;k<plen;k++)m+=a[k];m/=plen;
    float ss=0;for(int k=0;k<plen;k++){float p=a[k]-m;ss+=p*p;}
    mean[2*i+c]=m;inv[2*i+c]=1/std::max(std::sqrt(ss),1e-9f);
   }
  }
  auto addTop=[&](int i,float v){for(int t=0;t<3;t++)if(v>tops[3*i+t])std::swap(v,tops[3*i+t]);};
  for(int i=0;i<ne;i++)for(int j=i+1;j<ne;j++){
   float s=0;
   for(int c=0;c<2;c++){
    auto a=channels[c]+e[i].k-h,b=channels[c]+e[j].k-h;
    float dot=0;for(int k=0;k<plen;k++)dot+=(a[k]-mean[2*i+c])*(b[k]-mean[2*j+c]);
    s+=dot*inv[2*i+c]*inv[2*j+c]*.5f;
   }
   s=clip(s);addTop(i,s);addTop(j,s);
  }
  for(int i=0;i<ne;i++){
   e[i].repeat=(tops[3*i]+tops[3*i+1]+tops[3*i+2])/std::min(3,ne-1);
   if(i){
    const int a=e[i-1].k,b=e[i].k;float dt=(b-a)/fs;
    if(dt<.4f&&smooth[b]<smooth[a]){
     float trough=(std::min(smooth[a],smooth[b])-minRange(smooth,a,b))/std::max(.15f,std::min(std::abs(smooth[a]),std::abs(smooth[b])));
     e[i].shoulder=.2f+.8f*(.4f*clip((dt-.245f)/.155f)+.6f*clip(trough/.9f));
    }
   }
   tmp[i]=e[i].opt*(.85f+.15f*e[i].repeat);
  }
  const float credref=std::max(.35f,.85f*quant(ne,.75f));
  for(int i=0;i<ne;i++)tmp[i]=e[i].amp;
  float ampref=std::max(.0015f,quant(ne,.5f));for(int k=0;k<n;k++)tmp[k]=activity(env[0][k],env[1][k]);
  float ref=std::max(.002f,quant(n,.65f));
  int margin=rnd(.2f*fs);float qs=0,mos=0,mow=0;
  for(int k=0;k<n;k++){
   smooth[k]=(k<margin||k>=n-margin)?0.f:clip((.35f+.65f*f.morph[k])*std::exp(-2.4f*f.motion[k]*f.motion[k])*clip(std::sqrt(activity(env[0][k],env[1][k])/ref),.30f,1.f),.08f,1.f);
   qs+=smooth[k];float wt=std::max(smooth[k],1e-6f);mos+=f.motion[k]*wt;mow+=wt;
  }
  float total=0,opt=0,rep=0,con=0;int qh=rnd(.1f*fs);
  for(int i=0;i<ne;i++){
   auto &v=e[i];float a=v.opt*(.85f+.15f*v.repeat);
   float cred=clip(std::sqrt(a/credref),.15f,1.f);
   float t=std::max(0.f,v.amp/ampref-3)/4;
   v.w=cred/std::sqrt(1+t*t)*v.shoulder;float s=0;
   int l=std::max(0,v.k-qh),u=std::min(n-1,v.k+qh);
   for(int k=l;k<=u;k++){s+=smooth[k];}v.q=s/(u-l+1);v.ct=v.w*v.q;total+=v.ct;
   opt+=v.opt;rep+=v.repeat;con+=clip(v.cc)*v.balance;
  }
  r.effective=qs/fs;r.count=total;r.concordance=clip(con/ne);
  r.global=60*total/std::max(r.effective,1e-9f);
  float rr[3]{};int nr=0,start=margin,span=n-2*margin;
  for(int b=0;b<3;b++){
   int end=start+span/3+(b<span%3);float ss=0,ct=0;
   for(int k=start;k<end;k++)ss+=smooth[k]/fs;
   for(int i=0;i<ne;i++)if(e[i].k>=start&&e[i].k<end)ct+=e[i].ct;
   if(ss>=1)rr[nr++]=60*ct/ss;
   start=end;
  }
  std::copy(rr,rr+nr,tmp);float med=nr>=2?quant(nr,.5f):r.global;
  float rate=.8f*r.global+.2f*clip(med,.75f*r.global,1.25f*r.global);
  int k=std::max(0,std::min(RateN-1,int(std::floor(rate-36+.5f))));
  float best=-1;int jbest=-1;
  for(int j=0;j<RateN;j++)if(std::abs(36+j-rate)<=std::max(5.f,.11f*rate)){
   float s=f.spectrum[j]+.2f*std::max(f.autocorrelation[j],0.f);
   if(s>best){best=s;jbest=j;}
  }
  if(jbest>=0){float b=.12f*clip(best);rate=(1-b)*rate+b*(36+jbest);}
  r.statistical=rate;
  for(int i=0;i<nr;i++)tmp[i]=std::abs(rr[i]-med);
  float stability=nr>=2?clip(1-quant(nr,.5f)/std::max(med,1.f)):.3f;
  r.quality=.35f*opt/ne+.16f*r.concordance+.17f*rep/ne+.12f*(1-mos/std::max(mow,1e-6f))+.1f*stability+.1f*std::min(1.f,f.spectrum[k]+std::max(f.autocorrelation[k],0.f));
  if(r.effective<3.5f||total<2.5f||r.concordance<.22f||std::min(mad(f.red,n),mad(f.ir,n))<.0012f){r.reason=Reason::Insufficient;return r;}
  if(rate<35||rate>185){r.reason=Reason::Range;return r;}
  if(r.quality<Threshold){r.reason=Reason::Confidence;return r;}
  r.bpm=5*rnd(rate/5);r.reason=Reason::Accepted;return r;
 }
};
}}
