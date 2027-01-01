#pragma once
// Opt-in wrist PPG research candidate only. No sensor, storage or timer ownership.
// Frequency-domain motion suppression inspired by the published SmartBand concept;
// independent implementation, no imported upstream code or personal samples.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace lab { namespace wrist_motion {
constexpr unsigned Samples=500, Channels=5, Bins=49;
constexpr float Fs=50.0f, F0=0.60f, Df=0.05f, Pi=3.14159265358979323846f;
struct Sample{uint32_t red,ir;int16_t xMg,yMg,zMg;};
struct Eligibility{bool wrist,contact,timing,motion,shutdownVerified;};
enum class Reason:uint8_t{Ok,Ineligible,Signal,Motion,Ambiguous,Unstable};
struct Result{Reason reason=Reason::Ineligible;uint16_t bpm=0;float candidateHz=0,rawPeakHz=0,motionMg=0,score=0,confidence=0;};
// Caller owns a single reusable workspace; no heap or large automatic arrays.
struct Bin{float optical=0,motion=0,score=0,ir=0,red=0,phase=0;};
struct Workspace { float window[Samples]; Bin full[Bins], left[Bins], right[Bins]; };
inline float frequency(unsigned k){return F0+Df*k;}
inline float value(const Sample&s,unsigned c){switch(c){case 0:return float(s.red);case 1:return float(s.ir);case 2:return float(s.xMg);case 3:return float(s.yMg);default:return float(s.zMg);}}
inline float sq(float x){return x*x;}
inline float clamp(float x,float lo,float hi){return std::max(lo,std::min(hi,x));}
struct Trend{float mean=0,slope=0,rms=0;};
inline bool spectrum(const Sample* s,unsigned n,Bin* out,float* window){
 Trend t[Channels];float sumW=0;const float mid=(n-1)*0.5f;float xx=0;
 for(unsigned i=0;i<n;++i){float u=i-mid;xx+=u*u;window[i]=0.5f-0.5f*std::cos(2*Pi*i/(n-1));sumW+=window[i];for(unsigned c=0;c<Channels;++c){const float v=value(s[i],c);t[c].mean+=v;t[c].slope+=u*v;}}
 for(auto& q:t){q.mean/=n;q.slope/=xx;}
 for(unsigned i=0;i<n;++i)for(unsigned c=0;c<Channels;++c){const float d=value(s[i],c)-t[c].mean-(i-mid)*t[c].slope;t[c].rms+=d*d;}
 for(auto& q:t)q.rms=std::sqrt(q.rms/n);
 // Require real AC and reject high aggregate motion. These are candidate limits,
 // not permission to bypass the existing contact, movement or timing gate.
 if(t[0].rms<1.2f||t[1].rms<1.2f||t[0].mean<12000||t[1].mean<12000)return false;
 if(std::sqrt(sq(t[2].rms)+sq(t[3].rms)+sq(t[4].rms))>120.0f)return false;
 for(unsigned k=0;k<Bins;++k){
  float re[Channels]{},im[Channels]{};const float w=2*Pi*frequency(k)/Fs, cs=std::cos(w),sn=std::sin(w);float co=1,si=0;
  for(unsigned i=0;i<n;++i){for(unsigned c=0;c<Channels;++c){const float d=(value(s[i],c)-t[c].mean-(i-mid)*t[c].slope)*window[i];re[c]+=d*co;im[c]-=d*si;}const float next=co*cs-si*sn;si=si*cs+co*sn;co=next;}
  float amp2[Channels];for(unsigned c=0;c<Channels;++c){re[c]*=2/sumW;im[c]*=2/sumW;amp2[c]=sq(re[c])+sq(im[c]);}
  Bin b;b.red=amp2[0]/(2*sq(t[0].rms));b.ir=amp2[1]/(2*sq(t[1].rms));
  b.phase=(re[0]*re[1]+im[0]*im[1])/std::max(1e-6f,std::sqrt(amp2[0]*amp2[1]));
  // Prefer dual-channel evidence; tolerate weaker red, not uncorrelated motion.
  b.optical=(0.7f*b.ir+0.3f*b.red)*clamp((b.phase-0.2f)/0.6f,0,1);
  b.motion=std::sqrt(amp2[2]+amp2[3]+amp2[4]);out[k]=b;
 }
 // A Hann lobe spans neighboring bins; penalize overlap, not a single exact bin.
 // Use absolute mg plus neighborhood power, so quiet accelerometer noise isn't
 // mistaken for strong artifact just because it is the largest motion bin.
 for(unsigned k=0;k<Bins;++k){
  float m=0;for(int j=-2;j<=2;++j){int ix=int(k)+j;if(ix>=0&&ix<int(Bins))m=std::max(m,out[ix].motion*(j==0?1.0f:(std::abs(j)==1?0.9f:0.7f)));}
  const float excess=std::max(0.0f,m-3.0f);out[k].score=out[k].optical/(1.0f+sq(excess/6.0f));
  // Strong coincident motion: HR and artifact are not identifiable in this bin.
  if(m>=16.0f||out[k].ir<0.025f||out[k].red<0.018f||out[k].phase<0.45f)out[k].score=0;
 }
 return true;
}
inline unsigned champion(const Bin* s,bool raw=false){unsigned k=0;for(unsigned i=1;i<Bins;++i)if((raw?s[i].optical:s[i].score)>(raw?s[k].optical:s[k].score))k=i;return k;}
inline bool localSupport(const Bin* s,unsigned k){
 unsigned near=k;float far=0;for(unsigned i=0;i<Bins;++i){if(std::abs(int(i)-int(k))<=4){if(s[i].score>s[near].score)near=i;}else if(std::abs(int(i)-int(k))>=6)far=std::max(far,s[i].score);}
 return s[near].score>=0.030f&&s[near].score>=1.10f*far;
}
inline Result estimate(const Sample* s,std::size_t n,const Eligibility& eligible,Workspace& w){
 Result r;if(!s||n!=Samples||!eligible.wrist||!eligible.contact||!eligible.timing||!eligible.motion||!eligible.shutdownVerified)return r;
 for(unsigned i=0;i<n;++i){if(s[i].red<12000||s[i].red>240000||s[i].ir<12000||s[i].ir>240000){r.reason=Reason::Signal;return r;}
  if(std::abs(int(s[i].xMg))>4000||std::abs(int(s[i].yMg))>4000||std::abs(int(s[i].zMg))>4000){r.reason=Reason::Motion;return r;}}
 if(!spectrum(s,n,w.full,w.window)||!spectrum(s,n/2,w.left,w.window)||!spectrum(s+n/2,n/2,w.right,w.window)){r.reason=Reason::Signal;return r;}
 unsigned raw=champion(w.full,true),k=champion(w.full);r.rawPeakHz=frequency(raw);r.candidateHz=frequency(k);r.motionMg=w.full[k].motion;r.score=w.full[k].score;
 if(r.score<0.025f){r.reason=w.full[raw].motion>=12?Reason::Motion:Reason::Signal;return r;}
 float runner=0,noise=0;unsigned nm=0;for(unsigned i=0;i<Bins;++i){int dist=std::abs(int(i)-int(k));if(dist>=5)runner=std::max(runner,w.full[i].score);if(dist>=4){noise+=w.full[i].score;++nm;}}
 r.confidence=r.score/std::max(0.001f,noise/std::max(1u,nm));
 if(r.score<runner*1.35f||r.confidence<3.5f){r.reason=Reason::Ambiguous;return r;}
 if(!localSupport(w.left,k)||!localSupport(w.right,k)){r.reason=Reason::Unstable;return r;}
 // This is a rough trend only. Quantize to 5 BPM; do not fabricate SpO2 or HRV.
 r.bpm=uint16_t(5*std::lround(r.candidateHz*60/5));r.reason=Reason::Ok;return r;
}
}}
