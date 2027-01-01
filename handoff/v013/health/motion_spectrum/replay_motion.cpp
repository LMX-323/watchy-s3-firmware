#include "wrist_motion_align.hpp"
#include <iostream>
#include <string>
using namespace lab::wrist_motion;
static Optical p[Samples];static Motion a[1024];static Sample s[Samples];static Workspace w;
int main(){
 std::string magic;unsigned n,m,b[5];if(!(std::cin>>magic>>n>>m)||magic!="WMS1"||n!=Samples||m<2||m>1024)return 2;
 for(auto& v:b)if(!(std::cin>>v)||v>1)return 2;
 for(unsigned i=0;i<n;++i)if(!(std::cin>>p[i].atMs>>p[i].red>>p[i].ir))return 2;
 for(unsigned i=0;i<m;++i){int x,y,z;if(!(std::cin>>a[i].atMs>>x>>y>>z)||x<-4000||x>4000||y<-4000||y>4000||z<-4000||z>4000)return 2;a[i].xMg=int16_t(x);a[i].yMg=int16_t(y);a[i].zMg=int16_t(z);}
 std::string extra;if(std::cin>>extra)return 2;
 const auto aligned=align(p,n,a,m,s);
 if(aligned!=Align::Ok){std::cout<<"{\"alignment\":"<<unsigned(aligned)<<",\"reason\":1,\"bpm\":0}\n";return 0;}
 const Eligibility e{bool(b[0]),bool(b[1]),bool(b[2]),bool(b[3]),bool(b[4])};auto r=estimate(s,n,e,w);
 std::cout<<"{\"alignment\":0,\"reason\":"<<unsigned(r.reason)<<",\"bpm\":"<<r.bpm<<",\"raw_peak_hz\":"<<r.rawPeakHz<<",\"candidate_hz\":"<<r.candidateHz<<",\"motion_mg\":"<<r.motionMg<<",\"score\":"<<r.score<<",\"confidence\":"<<r.confidence<<"}\n";
 return 0;
}
