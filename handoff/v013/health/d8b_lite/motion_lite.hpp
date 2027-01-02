#pragma once
// New research-only D2-lite student. Not frozen D8b and not medically validated.
// Preserve raw optical path, independent held-out fit, no estimated-HR objective.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../daily_d8b/bandpass.hpp"
namespace lab { namespace d8blite {
enum class Design:uint8_t {None,Base4,Quad10,Mix10,Lag12,Abs10,Pair};
struct MotionResult{bool ok=false;Design model=Design::None;float gainRed=0,gainIr=0;};
template<class Storage,int Denominator,int Limit>
class MotionWorkspaceT {
 static constexpr int N=700,P=10;
 Storage d_[P][N]{}; float scale_[P]{};
 float blend_[N]{},tmp_[N]{},sort_[N]{};
 double pad_[N+30]{};
 float gram_[P*(P+1)/2]{},rhs_[2][P]{},coef_[2][P]{},rotmp_[P]{};
 static size_t offset(int i,int j){return size_t(i)*(i+1)/2+j;}
 static int ix(int k,int n){return std::max(0,std::min(k,n-1));}
 static float hann(int k,int width){return std::max(.03f,.5f-.5f*std::cos(6.2831853071795864769f*k/(width-1)));}
 float median(int n){std::sort(sort_,sort_+n);return (sort_[(n-1)/2]+sort_[n/2])*.5f;}
 float mad(const float* x,int n){std::copy(x,x+n,sort_);float m=median(n);for(int k=0;k<n;k++)sort_[k]=std::abs(x[k]-m);return 1.4826f*median(n);}
 static float var(const float* x,int n){float m=0,s=0;for(int k=0;k<n;k++)m+=x[k];m/=n;for(int k=0;k<n;k++){float z=x[k]-m;s+=z*z;}return s/n;}
 static float base(int k,float center){float t=(k-center)/150.f;return .25f+.75f*std::exp(-.5f*t*t);}
 void row(int k,int p){for(int j=0;j<p;j++)rotmp_[j]=d_[j][k]*scale_[j];}
 float estimate(int c,int p){float s=0;for(int j=0;j<p;j++)s+=rotmp_[j]*coef_[c][j];return s;}
 bool solve(int p){
  for(int i=0;i<p;i++)for(int j=0;j<=i;j++){
   float a=gram_[offset(i,j)];for(int k=0;k<j;k++)a-=gram_[offset(i,k)]*gram_[offset(j,k)];
   if(i==j){if(!(a>0)||!std::isfinite(a))return false;gram_[offset(i,i)]=std::sqrt(a);}
   else gram_[offset(i,j)]=a/gram_[offset(j,j)];
  }
  for(int c=0;c<2;c++){
   for(int i=0;i<p;i++){float x=rhs_[c][i];for(int j=0;j<i;j++)x-=gram_[offset(i,j)]*coef_[c][j];coef_[c][i]=x/gram_[offset(i,i)];}
   for(int i=p-1;i>=0;i--){float x=coef_[c][i];for(int j=i+1;j<p;j++)x-=gram_[offset(j,i)]*coef_[c][j];coef_[c][i]=x/gram_[offset(i,i)];if(!std::isfinite(coef_[c][i]))return false;}
  }
  return true;
 }
 bool fit(const float* const x[2],int n,int p,const float limit[2],float* const pred[2]){
  int step=std::max(60,(n+4)/5),width=2*step,gap=8;
  for(int c=0;c<2;c++){std::fill(pred[c],pred[c]+n,0.f);}std::fill(blend_,blend_+n,0.f);
  for(int start=-step;start<n;start+=step){
   int lo=std::max(0,start),hi=std::min(n,start+width);
   if(hi-lo<5)continue;
   int left=std::max(0,lo-gap),right=std::min(n,hi+gap),count=left+n-right;
   if(count<std::max(100,2*p))continue;
   float center=(lo+hi-1)*.5f;
   for(int i=0;i<count;i++){int k=i<left?i:i-left+right;tmp_[i]=base(k,center);}
   for(int it=0;it<2;it++){
    std::fill(gram_,gram_+p*(p+1)/2,0.f);for(auto& v:rhs_)std::fill(v,v+p,0.f);
    for(int q=0;q<count;q++){
     int k=q<left?q:q-left+right;row(k,p);float a=tmp_[q],r0=a*x[0][k],r1=a*x[1][k];
     for(int i=0;i<p;i++){rhs_[0][i]+=rotmp_[i]*r0;rhs_[1][i]+=rotmp_[i]*r1;float wi=a*rotmp_[i];for(int j=0;j<=i;j++)gram_[offset(i,j)]+=wi*rotmp_[j];}
    }
    for(int i=0;i<p;i++)gram_[offset(i,i)]+=count*.075f;
    if(!solve(p))return false;
    if(it==0){
     float sc[2]{};
     // Recompute residuals rather than retaining 2*n additional floats.
     // The same order statistics are used, with held-out optics never used.
     for(int c=0;c<2;c++){
      for(int q=0;q<count;q++){int k=q<left?q:q-left+right;row(k,p);sort_[q]=x[c][k]-estimate(c,p);}
      float md=median(count);
      for(int q=0;q<count;q++){int k=q<left?q:q-left+right;row(k,p);sort_[q]=std::abs(x[c][k]-estimate(c,p)-md);}
      sc[c]=std::max(.001f,1.4826f*median(count));
     }
     for(int q=0;q<count;q++){int k=q<left?q:q-left+right;row(k,p);
      float a=(x[0][k]-estimate(0,p))/sc[0],b=(x[1][k]-estimate(1,p))/sc[1],e=std::sqrt(.5f*(a*a+b*b));
      tmp_[q]=base(k,center)*std::min(1.f,2.5f/std::max(e,1e-12f));}

    }
   }
   for(int k=lo;k<hi;k++){float h=hann(k-start,width);row(k,p);for(int c=0;c<2;c++)pred[c][k]+=h*estimate(c,p);blend_[k]+=h;}
  }
  for(int c=0;c<2;c++)for(int k=0;k<n;k++)pred[c][k]=std::max(-limit[c],std::min(limit[c],pred[c][k]/std::max(blend_[k],1e-12f)));
  return true;
 }
 // Per-column quantization after frozen-scale normalization. Step >= Q11
 // so tiny feature differences do not create unstable precision. If a rare
 // larger feature exceeds the fixed range, widen its representation; no clipping.
 bool encode(int j,int n){
  float mean=0,ss=0,ma=0;
  for(int k=0;k<n;k++){mean+=tmp_[k];}mean/=n;
  for(int k=0;k<n;k++){tmp_[k]-=mean;ss+=tmp_[k]*tmp_[k];}
  float sigma=std::max(3.f,std::sqrt(ss/n));
  for(int k=0;k<n;k++){tmp_[k]/=sigma;ma=std::max(ma,std::abs(tmp_[k]));}
  scale_[j]=std::max(1.f/Denominator,ma/Limit);
  if(!std::isfinite(scale_[j]))return false;
  for(int k=0;k<n;k++){long q=std::lround(tmp_[k]/scale_[j]);if(q>Limit||q<-Limit)return false;d_[j][k]=Storage(q);}
  return true;
 }
 bool design(const float* const a[3],int n){
  using lab::d8b::bandpass;
  for(int c=0;c<3;c++){if(!bandpass(a[c],tmp_,n,50,pad_)||!encode(c,n))return false;}
  for(int k=0;k<n;k++)tmp_[k]=std::sqrt(a[0][k]*a[0][k]+a[1][k]*a[1][k]+a[2][k]*a[2][k]);
  if(!bandpass(tmp_,tmp_,n,50,pad_)||!encode(3,n))return false;
  float med[3];for(int c=0;c<3;c++){std::copy(a[c],a[c]+n,sort_);med[c]=median(n);}
  const int u[]={0,1,2,0,0,1},v[]={0,1,2,1,2,2};
  for(int j=0;j<6;j++){
   for(int k=0;k<n;k++)tmp_[k]=(a[u[j]][k]-med[u[j]])*(a[v[j]][k]-med[v[j]])/100.f;
   if(!bandpass(tmp_,tmp_,n,50,pad_)||!encode(4+j,n))return false;
  }
  return true;
 }
public:
 static constexpr uint16_t maxSamples=N;
 MotionResult correct(const float* red,const float* ir,const float* ax,const float* ay,const float* az,int n,float fs,float* outRed,float* outIR,Design selection=Design::Quad10) {
  MotionResult r{};
  if(n<300||n>N||fs!=50||!red||!ir||!ax||!ay||!az||!outRed||!outIR||outRed==outIR||outRed==red||outRed==ir||outIR==red||outIR==ir||outRed==ax||outRed==ay||outRed==az||outIR==ax||outIR==ay||outIR==az||selection!=Design::Quad10)return r;
  const float* x[]={red,ir};const float* a[]={ax,ay,az};float* out[]={outRed,outIR};float energy[2]={0,0},limit[2]={0,0};
  for(int k=0;k<n;k++){
   for(int c=0;c<2;c++){if(!std::isfinite(x[c][k]))return r;energy[c]+=x[c][k]*x[c][k];}
   for(int c=0;c<3;c++)if(!std::isfinite(a[c][k])||std::abs(a[c][k])>4000)return r;
  }
  for(int c=0;c<2;c++){energy[c]=std::max(energy[c],1e-12f);limit[c]=6*std::max(.003f,mad(x[c],n));std::copy(x[c],x[c]+n,out[c]);}
  float movement=0;for(int c=0;c<3;c++){if(!lab::d8b::bandpass(a[c],tmp_,n,50,pad_))return r;movement+=var(tmp_,n);}
  if(std::sqrt(movement)<4){r.ok=true;return r;}
  if(!design(a,n)||!fit(x,n,P,limit,out))return MotionResult{};
  {
   float gain[2]{};
   for(int c=0;c<2;c++){float loss=0;for(int k=0;k<n;k++){float z=x[c][k]-out[c][k];loss+=z*z;}gain[c]=1-loss/energy[c];}
   float score=(std::max(gain[0],0.f)+std::max(gain[1],0.f))*.5f-.02f;
   if(score>0){r.model=Design::Quad10;r.gainRed=gain[0]>=.035f?gain[0]:0;r.gainIr=gain[1]>=.035f?gain[1]:0;
    for(int c=0;c<2;c++)for(int k=0;k<n;k++)out[c][k]=x[c][k]-(gain[c]>=.035f?out[c][k]:0.f);}
   else for(int c=0;c<2;c++)std::copy(x[c],x[c]+n,out[c]);
  }
  r.ok=true;return r;
 }
};
using MotionWorkspace=MotionWorkspaceT<int16_t,2048,32760>;
// Optional offline ablation only: these types are not the default pipeline.
using MotionWorkspaceQ5=MotionWorkspaceT<int8_t,32,125>;
using MotionWorkspaceQ6=MotionWorkspaceT<int8_t,64,125>;
static_assert(sizeof(MotionWorkspaceQ5)<=22000,"Q5 research workspace budget");
static_assert(sizeof(MotionWorkspaceQ6)<=22000,"Q6 research workspace budget");
static_assert(sizeof(MotionWorkspace)<=29000,"D2-lite workspace exceeded research memory budget");
}}
