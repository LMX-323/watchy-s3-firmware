#include "wrist_adaptive_window.hpp"
#include <iostream>
#include <string>
using namespace lab::wrist_motion;
static Pair p[1024];static Motion a[1024];static Sample s[Samples];static Workspace w;
int main(){
 std::string magic;unsigned n,m,profile,wrist,off;
 if(!(std::cin>>magic>>n>>m>>profile>>wrist>>off)||magic!="WAD1"||n==0||n>1024||m<2||m>1024||profile>1||wrist>1||off>1)return 2;
 for(unsigned i=0;i<n;++i){unsigned f;if(!(std::cin>>p[i].p.atMs>>p[i].p.red>>p[i].p.ir>>p[i].seq>>p[i].segment>>f)||f>1)return 2;p[i].admitted=bool(f);}
 for(unsigned i=0;i<m;++i){int x,y,z;if(!(std::cin>>a[i].atMs>>x>>y>>z)||std::abs(x)>4000||std::abs(y)>4000||std::abs(z)>4000)return 2;a[i].xMg=int16_t(x);a[i].yMg=int16_t(y);a[i].zMg=int16_t(z);}
 std::string more;if(std::cin>>more)return 2;
 auto q=analyze(p,n,a,m,profile?Profile::W4K:Profile::W200,bool(wrist),bool(off),s,w);
 std::cout<<"{\"reason\":"<<unsigned(q.reason)<<",\"first\":"<<q.window.first<<",\"n\":"<<q.window.count<<",\"bpm\":"<<q.estimate.bpm<<",\"raw_peak_hz\":"<<q.estimate.rawPeakHz<<",\"candidate_hz\":"<<q.estimate.candidateHz<<",\"score\":"<<q.estimate.score<<",\"confidence\":"<<q.estimate.confidence<<"}\n";
}
