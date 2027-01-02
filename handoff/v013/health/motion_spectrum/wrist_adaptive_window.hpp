#pragma once
#include "wrist_motion_align.hpp"
namespace lab { namespace wrist_motion {
// Experimental C: select by time/quality flags only, never by desired BPM.
// All original eligible samples and the true time axis are preserved.
constexpr unsigned AdaptiveMin=300; // nominal 6 s at effective 50 pairs/s
struct Pair { Optical p; uint16_t seq,segment; bool admitted; };
struct Window { unsigned first=0,count=0; };
enum class AdaptiveReason:uint8_t {Ok,NoWindow,Unsafe,Timing,Motion,Signal,Ambiguous,Unstable,TooFewCycles};
struct AdaptiveResult {AdaptiveReason reason=AdaptiveReason::NoWindow;Window window;Result estimate;};
enum class Profile:uint8_t{W200,W4K};
inline bool motionOrder(const Motion*a,unsigned m) {
 if(!a||m<2||m>1024)return false;
 for(unsigned j=0;j<m;++j)if((j&&a[j].atMs<=a[j-1].atMs)||std::abs(int(a[j].xMg))>4000||std::abs(int(a[j].yMg))>4000||std::abs(int(a[j].zMg))>4000)return false;
 return true;
}
inline bool bracket(const Motion*a,unsigned m,uint32_t t,unsigned&j) {
 while(j+1<m&&a[j+1].atMs<t)++j;
 return j+1<m&&a[j].atMs<=t&&t<=a[j+1].atMs&&a[j+1].atMs-a[j].atMs<=60;
}
// Longest first, earliest on equal length. Gaps, segment changes, reset or
// unadmitted samples clear current run. No interpolation of optical samples.
// A missing accelerometer bracket trims a boundary or splits a run.
inline Window select(const Pair*p,unsigned n,const Motion*a,unsigned m) {
 Window best{}; if(!p||n>1024||!motionOrder(a,m))return best;
 unsigned start=0,count=0,j=0;
 for(unsigned i=0;i<n;++i){
  const auto&v=p[i];
  bool valid=v.admitted&&v.p.red>=12000&&v.p.red<=240000&&v.p.ir>=12000&&v.p.ir<=240000&&bracket(a,m,v.p.atMs,j);
  bool consecutive=i&&p[i-1].seq+1u==v.seq&&p[i-1].segment==v.segment&&v.p.atMs>p[i-1].p.atMs&&v.p.atMs-p[i-1].p.atMs>=15&&v.p.atMs-p[i-1].p.atMs<=25;
  if(!valid){count=0;continue;}
  if(!count||!consecutive){start=i;count=1;}else if(count<Samples)++count;
  if(count>best.count){best.first=start;best.count=count;}
 }
 return best;
}
// Preserve profile-specific secondary motion safety, using the selected
// window, not earlier or later activity. Physical per-row gate remains required.
inline bool secondaryMotion(const Motion*a,unsigned m,uint32_t lo,uint32_t hi,Profile p) {
 unsigned anchor=0;while(anchor+1<m&&a[anchor+1].atMs<=lo)++anchor;
 if(a[anchor].atMs>lo)return false;
 unsigned count=0,minor=0,streak=0,maxStreak=0,maxDelta=0,maxAnchor=0;
 auto dist=[](const Motion&x,const Motion&y){return unsigned(std::abs(int(x.xMg)-y.xMg)+std::abs(int(x.yMg)-y.yMg)+std::abs(int(x.zMg)-y.zMg));};
 const Motion base=a[anchor];Motion last=base;
 for(unsigned k=anchor+1;k<m&&a[k].atMs<=hi;++k){
  unsigned d=dist(a[k],last),r=dist(a[k],base);last=a[k];++count;
  maxDelta=std::max(maxDelta,d);maxAnchor=std::max(maxAnchor,r);
  if(d>25){++minor;maxStreak=std::max(maxStreak,++streak);}else streak=0;
  if(p==Profile::W200&&(maxDelta>60||maxAnchor>75||maxStreak>=3||(count>=25&&minor*20>count+40)))return false;
  if(p==Profile::W4K&&(maxDelta>90||maxAnchor>160||maxStreak>8||(count>=100&&minor*5>count+40)))return false;
 }
 return count>=100 && (p==Profile::W200?minor*20<=count:minor*5<=count);
}
inline bool fill(const Pair*p,Window w,const Motion*a,unsigned m,Sample*out) {
 if(w.count<AdaptiveMin||w.count>Samples||!motionOrder(a,m))return false;
 const uint32_t lo=p[w.first].p.atMs,hi=p[w.first+w.count-1].p.atMs;
 const float nominal=20.f*(w.count-1);
 if(hi<=lo||hi-lo<.94f*nominal||hi-lo>1.06f*nominal)return false;
 unsigned j=0;
 for(unsigned i=0;i<w.count;++i){
  const auto&q=p[w.first+i];
  if(!q.admitted||(i&&(q.seq!=p[w.first+i-1].seq+1u||q.segment!=p[w.first+i-1].segment||q.p.atMs<=p[w.first+i-1].p.atMs||q.p.atMs-p[w.first+i-1].p.atMs<15||q.p.atMs-p[w.first+i-1].p.atMs>25))||!bracket(a,m,q.p.atMs,j))return false;
  float f=float(q.p.atMs-a[j].atMs)/(a[j+1].atMs-a[j].atMs);
  auto lerp=[f](int16_t x,int16_t y){return int16_t(std::lround(x+(y-x)*f));};
  out[i]={q.p.red,q.p.ir,lerp(a[j].xMg,a[j+1].xMg),lerp(a[j].yMg,a[j+1].yMg),lerp(a[j].zMg,a[j+1].zMg)};
 }
 return true;
}
// Baseline discontinuities cannot become a pulse after detrending.
inline bool baseline(const Sample*s,unsigned n,unsigned c){
 float sum=0,xy=0,xx=0,mid=(n-1)*.5f;
 for(unsigned k=0;k<n;++k){float v=value(s[k],c),t=k-mid;if(v<12000||v>240000)return false;sum+=v;xy+=t*v;xx+=t*t;}
 float dc=sum/n,slope=xy/xx;
 if(std::abs(slope)*n/dc>.06f)return false;
 float last=0;
 for(unsigned k=0;k+25<=n;k+=25){float r=0;for(unsigned j=k;j<k+25;++j)r+=value(s[j],c)-dc-slope*(j-mid);r/=25;
  if(std::abs(r)>.01f*dc||(k&&std::abs(r-last)>.008f*dc))return false;
  last=r;
 }
 return true;
}
inline bool support(const Bin*s,unsigned k,unsigned n) {
 // Wider spectral main lobe at short duration: compare distinct peaks,
 // not adjacent bins of the same lobe. No threshold relaxation.
 const int radius=int(std::ceil(4.f*Samples/n));
 unsigned near=k;float far=0;
 for(unsigned i=0;i<Bins;++i){int d=std::abs(int(i)-int(k));if(d<=radius){if(s[i].score>s[near].score)near=i;}else if(d>=radius+2)far=std::max(far,s[i].score);}
 // Require strongest nearby peak to remain within ~12 BPM of full peak.
 return std::abs(int(near)-int(k))<=4&&s[near].score>=.030f&&s[near].score>=1.10f*far;
}
inline AdaptiveResult analyze(const Pair*p,unsigned n,const Motion*a,unsigned m,Profile profile,bool wrist,bool shutdownVerified,Sample*aligned,Workspace&w) {
 AdaptiveResult out;
 if(!wrist||!shutdownVerified||!aligned){out.reason=AdaptiveReason::Unsafe;return out;}
 out.window=select(p,n,a,m);
 auto q=out.window;
 if(q.count<AdaptiveMin)return out;
 if(!fill(p,q,a,m,aligned)){out.reason=AdaptiveReason::Timing;return out;}
 if(!secondaryMotion(a,m,p[q.first].p.atMs,p[q.first+q.count-1].p.atMs,profile)){out.reason=AdaptiveReason::Motion;return out;}
 if(!baseline(aligned,q.count,0)||!baseline(aligned,q.count,1)){out.reason=AdaptiveReason::Signal;return out;}
 unsigned h=q.count/2;
 if(!spectrum(aligned,q.count,w.full,w.window)||!spectrum(aligned,h,w.left,w.window)||!spectrum(aligned+h,q.count-h,w.right,w.window)){out.reason=AdaptiveReason::Signal;return out;}
 unsigned raw=champion(w.full,true),k=champion(w.full);Result r;
 r.rawPeakHz=frequency(raw);r.candidateHz=frequency(k);r.motionMg=w.full[k].motion;r.score=w.full[k].score;out.estimate=r;
 if(r.score<.025f||k==0||k==Bins-1){out.reason=AdaptiveReason::Signal;return out;}
 // At least four full cycles across the continuous window. A 6s window
 // is insufficient for a very slow pulse; ~8s or longer is then needed.
 if(float(q.count-1)*r.candidateHz/Fs<4.f){out.reason=AdaptiveReason::TooFewCycles;return out;}
 const int sep=int(std::ceil(5.f*Samples/q.count));
 float runner=0,noise=0;unsigned nm=0;
 for(unsigned i=0;i<Bins;++i){int d=std::abs(int(i)-int(k));if(d>=sep)runner=std::max(runner,w.full[i].score);if(d>=sep-1){noise+=w.full[i].score;++nm;}}
 r.confidence=r.score/std::max(.001f,noise/std::max(1u,nm));out.estimate=r;
 if(r.score<runner*1.35f||r.confidence<3.5f){out.reason=AdaptiveReason::Ambiguous;return out;}
 if(!support(w.left,k,q.count)||!support(w.right,k,q.count)){out.reason=AdaptiveReason::Unstable;return out;}
 r.bpm=uint16_t(5*std::lround(r.candidateHz*60/5));r.reason=Reason::Ok;out.reason=AdaptiveReason::Ok;out.estimate=r;
 return out;
}
}}
