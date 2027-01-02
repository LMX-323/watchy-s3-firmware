#pragma once
// Research port of the frozen D2 held-out motion correction.
// No firmware activation: bounded allocation is not proof of a device deadline.
// Red/IR inputs must already be percent-DC bandpassed; raw optical/R path is separate.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "bandpass.hpp"

namespace lab { namespace d8b {
struct MotionResult {
 bool ok=false; int model=0; float gainRed=0,gainIr=0;
};
class MotionWorkspace {
public:
 static constexpr int N=700, F=17, P=68;
 // 8 models, 3 robust solves per held-out block, no heap, no learned HR prior.
 // D2 model order: none, quadratic/global 0.008/0.075, quadratic/local,
 // expanded/global, expanded/local. Never downgrade to a heuristic.
 MotionResult correct(const float* red,const float* ir,const float* ax,const float* ay,const float* az,
                      int n,float fs,float* outRed,float* outIR) {
  MotionResult r{};
  if(n<300||n>N||fs!=50||!red||!ir||!ax||!ay||!az||!outRed||!outIR||outRed==outIR||
     outRed==red||outRed==ir||outIR==red||outIR==ir)return r;
  const float* optical[]={red,ir};const float* axes[]={ax,ay,az};float* out[]={outRed,outIR};
  double energy[2]={0,0},ampLimit[2]={0,0};
  for(int k=0;k<n;k++){
   for(int c=0;c<2;c++){if(!std::isfinite(optical[c][k]))return r;energy[c]+=double(optical[c][k])*optical[c][k];}
   for(int c=0;c<3;c++)if(!std::isfinite(axes[c][k])||std::abs(axes[c][k])>4000)return r;
  }
  for(int c=0;c<2;c++){energy[c]=std::max(energy[c],1e-12);ampLimit[c]=6*std::max(mad(optical[c],n),.003);std::copy(optical[c],optical[c]+n,out[c]);}
  double movement=0;
  for(int c=0;c<3;c++){
   if(!bandpass(axes[c],features_[c],n,fs,pad_))return r;
   movement+=variance(features_[c],n);
  }
  if(std::sqrt(movement)<4){r.ok=true;return r;}
  for(int k=0;k<n;k++)tmp_[k]=float(std::sqrt(double(ax[k])*ax[k]+double(ay[k])*ay[k]+double(az[k])*az[k]));
  if(!bandpass(tmp_,features_[3],n,fs,pad_))return r;
  double med[3];for(int c=0;c<3;c++){std::copy(axes[c],axes[c]+n,sort_);med[c]=medianSorted(n);}
  static constexpr int u[]={0,1,2,0,0,1},v[]={0,1,2,1,2,2};
  for(int j=0;j<6;j++){
   for(int k=0;k<n;k++)tmp_[k]=float((axes[u[j]][k]-med[u[j]])*(axes[v[j]][k]-med[v[j]])/100.);
   if(!bandpass(tmp_,features_[4+j],n,fs,pad_))return r;
  }
  for(int c=0;c<4;c++){
   // np.gradient(base, axis=0), including first/last one-sided differences.
   for(int k=0;k<n;k++){int a=std::max(0,k-1),b=std::min(n-1,k+1);features_[10+c][k]=(features_[c][b]-features_[c][a])*5.f/float(b-a);}
  }
  for(int c=0;c<3;c++){
   for(int k=0;k<n;k++)tmp_[k]=float(std::abs(axes[c][k]-med[c]));
   if(!bandpass(tmp_,features_[14+c],n,fs,pad_))return r;
  }
  double best=0;
  for(int expanded=0;expanded<=1;expanded++){
   const int channels=expanded?17:10,nd=expanded?4:3,p=channels*nd;
   const int lags3[]={-4,0,4},lags4[]={-6,-2,2,6};
   for(int d=0;d<nd;d++)for(int c=0;c<channels;c++){
    int j=d*channels+c;column_[j]=uint8_t(c);delay_[j]=int8_t(expanded?lags4[d]:lags3[d]);
    double mean=0;for(int k=0;k<n;k++)mean+=shifted(j,k,n);
    mean_[j]=mean/n;double ss=0;
    for(int k=0;k<n;k++){double e=shifted(j,k,n)-mean_[j];ss+=e*e;}
    scale_[j]=1/std::max(std::sqrt(ss/n),3.);
   }
   for(int local=0;local<=1;local++)for(int strong=0;strong<=1;strong++){
    const int model=1+expanded*4+local*2+strong;
    if(!crossfit(optical,n,p,local,strong?.075:.008,ampLimit))return MotionResult{};
    double gain[2]={0,0};
    for(int c=0;c<2;c++){
     double loss=0;for(int k=0;k<n;k++){double e=optical[c][k]-pred_[c][k];loss+=e*e;}
     gain[c]=1-loss/energy[c];
    }
    const double score=(std::max(gain[0],0.)+std::max(gain[1],0.))/2-.02;
    if(score>best){
     best=score;r.model=model;
     r.gainRed=gain[0]>=.035?float(gain[0]):0;r.gainIr=gain[1]>=.035?float(gain[1]):0;
     for(int c=0;c<2;c++)for(int k=0;k<n;k++)out[c][k]=optical[c][k]-(gain[c]>=.035?pred_[c][k]:0);
    }
   }
  }
  r.ok=true;return r;
 }
private:
 float features_[F][N]{},pred_[2][N]{},blend_[N]{};
 float residual_[2][N]{},weights_[N]{},tmp_[N]{},sort_[N]{};
 double pad_[N+30]{};
 double gram_[P*(P+1)/2]{},rhs_[2][P]{},coef_[2][P]{},row_[P]{},mean_[P]{},scale_[P]{};
 uint8_t column_[P]{};int8_t delay_[P]{};
 static int ix(int i,int n){return std::max(0,std::min(i,n-1));}
 static size_t at(int i,int j){return size_t(i)*(i+1)/2+j;}
 float shifted(int j,int k,int n)const{return features_[column_[j]][ix(k+delay_[j],n)];}
 void row(int k,int n,int p){for(int j=0;j<p;j++)row_[j]=(shifted(j,k,n)-mean_[j])*scale_[j];}
 double medianSorted(int n){
  std::sort(sort_,sort_+n);return (double(sort_[(n-1)/2])+sort_[n/2])*.5;
 }
 double mad(const float* vals,int n){
  std::copy(vals,vals+n,sort_);double m=medianSorted(n);
  for(int k=0;k<n;k++)sort_[k]=float(std::abs(vals[k]-m));
  return 1.4826*medianSorted(n);
 }
 static double variance(const float* v,int n){double m=0,s=0;for(int k=0;k<n;k++)m+=v[k];m/=n;for(int k=0;k<n;k++){double z=v[k]-m;s+=z*z;}return s/n;}
 bool solve(int p){
  // SPD ridge normal equations, in-place packed lower Cholesky.
  for(int i=0;i<p;i++)for(int j=0;j<=i;j++){
   double x=gram_[at(i,j)];for(int k=0;k<j;k++)x-=gram_[at(i,k)]*gram_[at(j,k)];
   if(i==j){if(!(x>0)||!std::isfinite(x))return false;gram_[at(i,i)]=std::sqrt(x);}
   else gram_[at(i,j)]=x/gram_[at(j,j)];
  }
  for(int c=0;c<2;c++){
   for(int i=0;i<p;i++){double x=rhs_[c][i];for(int j=0;j<i;j++)x-=gram_[at(i,j)]*coef_[c][j];coef_[c][i]=x/gram_[at(i,i)];}
   for(int i=p-1;i>=0;i--){double x=coef_[c][i];for(int j=i+1;j<p;j++)x-=gram_[at(j,i)]*coef_[c][j];coef_[c][i]=x/gram_[at(i,i)];if(!std::isfinite(coef_[c][i]))return false;}
  }
  return true;
 }
 double predict(int c,int p)const{double v=0;for(int j=0;j<p;j++)v+=row_[j]*coef_[c][j];return v;}
 static double baseWeight(int i,double center,bool local){double t=(i-center)/150.;return local?.25+.75*std::exp(-.5*t*t):1.;}
 bool crossfit(const float* const optical[2],int n,int p,bool local,double ridge,const double limit[2]){
  constexpr int width=100,step=50,gap=8; // frozen fs=50, Python nearest-even round
  std::fill(blend_,blend_+n,0.f);for(auto& v:pred_)std::fill(v,v+n,0.f);
  for(int start=-step;start<n;start+=step){
   const int lo=std::max(0,start),hi=std::min(n,start+width);
   if(hi-lo<5)continue;
   const double center=(lo+hi-1)*.5;
   const int left=std::max(0,lo-gap),right=std::min(n,hi+gap),count=left+(n-right);
   if(count<std::max(100,2*p))continue;
   for(int it=0;it<count;it++){int k=it<left?it:it-left+right;weights_[it]=float(baseWeight(k,center,local));}
   for(int iteration=0;iteration<3;iteration++){
    std::fill(gram_,gram_+size_t(p)*(p+1)/2,0.);for(auto& v:rhs_)std::fill(v,v+p,0.);
    for(int it=0;it<count;it++){
     const int k=it<left?it:it-left+right;row(k,n,p);double w=weights_[it];
     const double r0=w*optical[0][k],r1=w*optical[1][k];
     for(int i=0;i<p;i++){
      rhs_[0][i]+=row_[i]*r0;rhs_[1][i]+=row_[i]*r1;
      double wi=w*row_[i];for(int j=0;j<=i;j++)gram_[at(i,j)]+=wi*row_[j];
     }
    }
    for(int i=0;i<p;i++)gram_[at(i,i)]+=count*ridge;
    if(!solve(p))return false;
    if(iteration==2)break; // last robust weight update is unused by frozen Python
    for(int it=0;it<count;it++){int k=it<left?it:it-left+right;row(k,n,p);for(int c=0;c<2;c++)residual_[c][it]=float(optical[c][k]-predict(c,p));}
    double scale[2]={std::max(mad(residual_[0],count),.001),std::max(mad(residual_[1],count),.001)};
    for(int it=0;it<count;it++){
     int k=it<left?it:it-left+right;double a=residual_[0][it]/scale[0],b=residual_[1][it]/scale[1];
     double e=std::sqrt((a*a+b*b)*.5);weights_[it]=float(baseWeight(k,center,local)*std::min(1.,2.5/std::max(e,1e-12)));
    }
   }
   for(int k=lo;k<hi;k++){
    double h=std::max(.03,.5-.5*std::cos(6.2831853071795864769*double(k-start)/(width-1)));
    row(k,n,p);for(int c=0;c<2;c++)pred_[c][k]+=float(h*predict(c,p));blend_[k]+=float(h);
   }
  }
  for(int c=0;c<2;c++)for(int k=0;k<n;k++){
   double v=pred_[c][k]/std::max(double(blend_[k]),1e-12);
   pred_[c][k]=float(std::max(-limit[c],std::min(limit[c],v)));
  }
  return true;
 }
};
}}
