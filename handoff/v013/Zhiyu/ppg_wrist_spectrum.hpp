#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>

// Experimental, manual, stationary wrist pulse estimate only. No SpO2,
// calibration, history bias, dynamic allocation or sensor control.
namespace lab { namespace wrist_spectrum {
constexpr size_t Count=500;
constexpr int MinBpm=40,MaxBpm=200,Step=2,Bins=(MaxBpm-MinBpm)/Step+1;
constexpr double Pi=3.14159265358979323846;
struct Peak {double bpm=0,amplitude=0,contrast=0,phase=0;bool valid=false;};
struct Result {uint16_t bpm=0;bool valid=false;double candidate=0;};
struct Trend {double mean=0,slope=0;bool valid=false;};
inline Trend trend(const uint32_t*x,size_t n,bool finger=false,bool settling=false){
 double sum=0,xy=0,xx=0,c=(n-1)*.5;
 for(size_t i=0;i<n;++i){if(x[i]<12000||x[i]>240000)return {};double t=i-c;sum+=x[i];xy+=t*x[i];xx+=t*t;}
 Trend a{sum/n,xy/xx,true};
 if(std::abs(a.slope)*n/a.mean>.06)return {};
 // A contact step is not a pulse: reject sustained residual baseline changes.
 const size_t block=finger?50:25;
 double prior=0;
 for(size_t k=0;k+block<=n;k+=block){
  double v=0;for(size_t i=k;i<k+block;++i)v+=double(x[i])-a.mean-a.slope*(i-c);
  v/=block;
  if(settling&&k<100){if(std::abs(v)>.12*a.mean)return {};prior=v;continue;}
  if(!settling&&(std::abs(v)>(finger?.015:.01)*a.mean||(k&&std::abs(v-prior)>(finger?.018:.008)*a.mean)))return {};
  prior=v;
 }
 return a;
}
inline Peak peak(const uint32_t*x,size_t n,double minContrast,double minAmp,bool corroboratedWhole=false,bool finger=false){
 const Trend a=trend(x,n,finger);if(!a.valid)return {};
 float win[Count];double wsum=0,c=(n-1)*.5;
 for(size_t i=0;i<n;++i){double h=.5-.5*std::cos(2*Pi*i/(n-1));wsum+=h;win[i]=float(h*(double(x[i])-a.mean-a.slope*(i-c)));}
 double powers[Bins]{},phases[Bins]{},total=0;int best=0;
 for(int b=0;b<Bins;++b){
  const double omega=2*Pi*(MinBpm+Step*b)/3000.0;
  const double co=std::cos(omega),si=std::sin(omega);
  double re=0,im=0,u=1,v=0;
  for(size_t i=0;i<n;++i){re+=win[i]*u;im-=win[i]*v;double nu=u*co-v*si;v=v*co+u*si;u=nu;}
  powers[b]=re*re+im*im;phases[b]=std::atan2(im,re);total+=powers[b];
  if(powers[b]>powers[best])best=b;
 }
 if(best==0||best==Bins-1||total<=0)return {};
 const double amp=2*std::sqrt(powers[best])/wsum;
 const double contrast=powers[best]/(total/Bins);
 if(contrast<minContrast||amp<minAmp||amp/a.mean<.000012||amp/a.mean>.08)return {};
 // Reject competing, comparably strong peaks outside the main-lobe width.
 const int separated=n==Count?7:13;
 for(int b=1;b<Bins-1;++b)if(!corroboratedWhole&&std::abs(b-best)>=separated&&powers[b]>=powers[b-1]&&powers[b]>powers[b+1]&&powers[b]>.80*powers[best])return {};
 double bpm=MinBpm+Step*best;
 const double den=powers[best-1]-2*powers[best]+powers[best+1];
 if(den<0)bpm+=Step*std::max(-.5,std::min(.5,.5*(powers[best-1]-powers[best+1])/den));
 return {bpm,amp,contrast,phases[best],true};
}
inline bool near(double a,double b,double tol){return std::abs(a-b)<=tol;}
struct Component {double re=0,im=0;};
inline Component component(const uint32_t*x,size_t n,double bpm){
 const auto a=trend(x,n);if(!a.valid)return {};
 const double w=2*Pi*bpm/3000.0,co=std::cos(w),si=std::sin(w),c=(n-1)*.5;
 double u=1,v=0;Component out{};
 for(size_t k=0;k<n;++k){const double y=(.5-.5*std::cos(2*Pi*k/(n-1)))*(double(x[k])-a.mean-a.slope*(k-c));out.re+=y*u;out.im-=y*v;double nu=u*co-v*si;v=v*co+u*si;u=nu;}
 return out;
}
inline bool phaseAgrees(const uint32_t*r,const uint32_t*i,size_t n,double bpm){
 const auto x=component(r,n,bpm),y=component(i,n,bpm);
 const double norm=std::sqrt((x.re*x.re+x.im*x.im)*(y.re*y.re+y.im*y.im));
 return norm>0&&(x.re*y.re+x.im*y.im)/norm>=.30;
}

inline Result estimate(const uint32_t*red,const uint32_t*ir,size_t n,bool quiet){
 if(!quiet||n!=Count||!trend(red,n).valid||!trend(ir,n).valid)return {};
 const Peak i=peak(ir,n,5.5,3.0),r=peak(red,n,4.0,2.0);
 if(!i.valid||!r.valid||!near(i.bpm,r.bpm,6)||!phaseAgrees(red,ir,n,i.bpm))return {};
 constexpr size_t half=Count/2;
 // When both full-window colors independently have a prominent matching
 // peak, allow an ambiguous secondary peak in the short IR half-windows.
 // Each half's strongest peak must still agree with the whole.
 const bool strongWhole=i.contrast>=10&&r.contrast>=9;
 const Peak i1=peak(ir,half,3.0,2.5,strongWhole),i2=peak(ir+half,half,3.0,2.5,strongWhole);
 const Peak r1=peak(red,half,2.8,1.5),r2=peak(red+half,half,2.8,1.5);
 if(!i1.valid||!i2.valid||!r1.valid||!r2.valid)return {};
 if(!near(i.bpm,i1.bpm,8)||!near(i.bpm,i2.bpm,8)||!near(i1.bpm,i2.bpm,10))return {};
 // Full RED must corroborate IR; both halves must be in-phase at IR's
 // frequency. One half may have a weak ambiguous RED peak (<5 ADC counts)
 // only if the other supplies an independently matching peak.
 const bool a1=r1.valid&&near(i.bpm,r1.bpm,10),a2=r2.valid&&near(i.bpm,r2.bpm,10);
 if(!a1&&!a2)return {};
 if((!a1&&r1.valid&&r1.amplitude>=5)||(!a2&&r2.valid&&r2.amplitude>=5))return {};
 if(!phaseAgrees(red,ir,half,i1.bpm)||!phaseAgrees(red+half,ir+half,half,i2.bpm))return {};
 // Exclude strong single-half artifacts, including contact changes, while
 // allowing weak but repeatable PPG. Both channels must exhibit the pulse.
 if(std::min(i1.amplitude,i2.amplitude)<.25*std::max(i1.amplitude,i2.amplitude)||
    (a1&&a2&&std::min(r1.amplitude,r2.amplitude)<.20*std::max(r1.amplitude,r2.amplitude)))return {};
 // Map to a coarse 5 BPM estimate, explicitly not a confidence interval.
 const double bpm=(2*i.bpm+r.bpm)/3;
 return {uint16_t(5*std::lround(bpm/5)),true};
}

// 200SPS/4-average wrist candidate. Both output channels remain 50 pairs/s.
// IR supplies the rate; RED must independently corroborate that frequency,
// but each short half need not choose RED's strongest, potentially noisy bin.
struct Projection {double amplitude=0,contrast=0,fraction=0,re=0,im=0;bool valid=false;};
inline Projection project(const uint32_t*x,size_t n,double bpm,bool finger=false){
 const auto a=trend(x,n,finger);if(!a.valid)return {};
 float win[Count];double wsum=0,c=(n-1)*.5;
 for(size_t k=0;k<n;++k){const double h=.5-.5*std::cos(2*Pi*k/(n-1));wsum+=h;win[k]=float(h*(double(x[k])-a.mean-a.slope*(k-c)));}
 auto at=[&](double f){const double w=2*Pi*f/3000.,co=std::cos(w),si=std::sin(w);double u=1,v=0;Component q{};
  for(size_t k=0;k<n;++k){q.re+=win[k]*u;q.im-=win[k]*v;const double nu=u*co-v*si;v=v*co+u*si;u=nu;}return q;};
 double sum=0,best=0;for(int b=0;b<Bins;++b){const auto z=at(MinBpm+Step*b);const double p=z.re*z.re+z.im*z.im;sum+=p;best=std::max(best,p);}
 if(sum<=0||best<=0)return {};
 const auto z=at(bpm);const double power=z.re*z.re+z.im*z.im,amp=2*std::sqrt(power)/wsum;
 if(amp/a.mean<.000012||amp/a.mean>.08)return {};
 return {amp,power/(sum/Bins),power/best,z.re,z.im,true};
}
inline bool coherent(const Projection&a,const Projection&b,double threshold){
 if(!a.valid||!b.valid)return false;
 const double norm=std::hypot(a.re,a.im)*std::hypot(b.re,b.im);
 return norm>0&&(a.re*b.re+a.im*b.im)/norm>=threshold;
}
inline Result estimate200(const uint32_t*red,const uint32_t*ir,size_t n,bool quiet){
 if(!quiet||n!=Count||!trend(red,n).valid||!trend(ir,n).valid)return {};
 const auto i=peak(ir,n,8.0,3.0);if(!i.valid)return {};
 const auto a=project(red,n,i.bpm),b=project(ir,n,i.bpm);
 if(!a.valid||a.amplitude<2.0||a.contrast<3.0||a.fraction<.65||!coherent(a,b,.65))return {};
 constexpr size_t h=Count/2;
 const auto i1=project(ir,h,i.bpm),i2=project(ir+h,h,i.bpm);
 const auto r1=project(red,h,i.bpm),r2=project(red+h,h,i.bpm);
 if(!i1.valid||!i2.valid||!r1.valid||!r2.valid)return {};
 for(const auto& q:{i1,i2})if(q.amplitude<2.5||q.contrast<3.0||q.fraction<.55)return {};
 for(const auto& q:{r1,r2})if(q.amplitude<1.5||q.contrast<1.5)return {};
 if(!coherent(r1,i1,.50)||!coherent(r2,i2,.50))return {};
 if(std::min(i1.amplitude,i2.amplitude)<.35*std::max(i1.amplitude,i2.amplitude)||
    std::min(r1.amplitude,r2.amplitude)<.25*std::max(r1.amplitude,r2.amplitude))return {};
 return {uint16_t(5*std::lround(i.bpm/5)),true};
}
// Low-range 200/4 profile: separate estimates for fingertip and wrist.
// Scale-independent spectral evidence, no subject-specific BPM prior.
// Retain the contact and drift gates in peak/project; tolerate one noisy
// RED half only if both full colors and both IR halves corroborate.
inline Result estimateLow4k(const uint32_t*red,const uint32_t*ir,size_t n,bool motionBounded){
 if(!motionBounded||n!=Count||!trend(red,n).valid||!trend(ir,n).valid)return {};
 const auto i=peak(ir,n,6.0,3.0),r=peak(red,n,3.3,2.0,true);
 if(!i.valid||!r.valid||!near(i.bpm,r.bpm,7))return {};
 const double bpm=(2*i.bpm+r.bpm)/3;
 const auto a=project(red,n,bpm),b=project(ir,n,bpm);
 if(!a.valid||!b.valid||a.fraction<.65||b.fraction<.75||!coherent(a,b,.65))return {};
 constexpr size_t h=Count/2;
 const auto i1=project(ir,h,bpm),i2=project(ir+h,h,bpm);
 const auto r1=project(red,h,bpm),r2=project(red+h,h,bpm);
 for(const auto& q:{i1,i2})if(!q.valid||q.amplitude<2.5||q.contrast<1.8||q.fraction<.40)return {};
 for(const auto& q:{r1,r2})if(!q.valid||q.amplitude<1.5||q.contrast<.55)return {};
 if(std::max(r1.contrast,r2.contrast)<1.7||!coherent(r1,i1,.60)||!coherent(r2,i2,.60))return {};
 if(std::min(i1.amplitude,i2.amplitude)<.30*std::max(i1.amplitude,i2.amplitude)||
    std::min(r1.amplitude,r2.amplitude)<.22*std::max(r1.amplitude,r2.amplitude))return {};
 return {uint16_t(5*std::lround(bpm/5)),true,bpm};
}
struct FingerResult {uint16_t bpm=0,ratioMilli=0;bool valid=false;};
inline FingerResult estimateFinger4k(const uint32_t*red,const uint32_t*ir,size_t n){
 if(n!=Count)return {};
 // Fixed 2-second settling discard, not a search for a desired value.
 // Check full contact/drift first; analyze the final eight seconds.
 for(size_t j=0;j<n;++j)if(red[j]<12000||red[j]>240000||ir[j]<12000||ir[j]>240000)return {};
 const auto fr=trend(red,n,true,true),fi=trend(ir,n,true,true);
 if(!fr.valid||!fi.valid)return {};
 constexpr size_t cut=100,h=200,m=400;
 red+=cut;ir+=cut;
 const auto r=peak(red,m,8.0,35,false,true),i=peak(ir,m,8.0,35,false,true);
 if(!r.valid||!i.valid||!near(r.bpm,i.bpm,5))return {};
 const double bpm=(r.bpm+i.bpm)/2;
 const auto a=project(red,m,bpm,true),b=project(ir,m,bpm,true);
 const auto r1=project(red,h,bpm,true),r2=project(red+h,h,bpm,true);
 const auto i1=project(ir,h,bpm,true),i2=project(ir+h,h,bpm,true);
 if(!coherent(a,b,.85)||!coherent(r1,i1,.85)||!coherent(r2,i2,.85))return {};
 for(const auto& q:{a,b,r1,r2,i1,i2})if(!q.valid||q.amplitude<25||q.fraction<.70)return {};
 for(const auto& q:{r1,r2,i1,i2})if(q.contrast<3.5)return {};
 const auto tr=trend(red,m,true),ti=trend(ir,m,true),tr1=trend(red,h,true),tr2=trend(red+h,h,true),ti1=trend(ir,h,true),ti2=trend(ir+h,h,true);
 if(!tr.valid||!ti.valid||!tr1.valid||!tr2.valid||!ti1.valid||!ti2.valid)return {};
 // Amplitude floor after narrow-band selection, not raw noisy RMS.
 for(double v:{a.amplitude/tr.mean,b.amplitude/ti.mean,r1.amplitude/tr1.mean,r2.amplitude/tr2.mean,i1.amplitude/ti1.mean,i2.amplitude/ti2.mean})if(v<.00075||v>.08)return {};
 const auto rp1=peak(red,h,3.5,25,true,true),rp2=peak(red+h,h,3.5,25,true,true),ip1=peak(ir,h,3.5,25,true,true),ip2=peak(ir+h,h,3.5,25,true,true);
 for(const auto& q:{rp1,rp2,ip1,ip2})if(!q.valid||!near(q.bpm,bpm,8))return {};
 if(std::min(r1.amplitude,r2.amplitude)<.35*std::max(r1.amplitude,r2.amplitude)||std::min(i1.amplitude,i2.amplitude)<.35*std::max(i1.amplitude,i2.amplitude))return {};
 // R is the optical ratio only: no calibration and no SpO2 conversion.
 const double ratio=(a.amplitude/tr.mean)/(b.amplitude/ti.mean);
 const double q1=(r1.amplitude/tr1.mean)/(i1.amplitude/ti1.mean),q2=(r2.amplitude/tr2.mean)/(i2.amplitude/ti2.mean);
 uint16_t rm=0;if(ratio>=.1&&ratio<=5&&std::abs(q1/ratio-1)<=.35&&std::abs(q2/ratio-1)<=.35)rm=uint16_t(std::lround(ratio*1000));
 return {uint16_t(std::lround(bpm)),rm,true};
}
}}
