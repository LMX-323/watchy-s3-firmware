#include "raw_window.hpp"
#include "motion_correct.hpp"
#include "prepared_features.hpp"
#include "event_density.hpp"
#include <cstdio>
#include <chrono>
using namespace lab::d8b;
// Host-only oracle runner: numeric stdin, one response line, never raw output.
// A device path must establish ready/time/ownership/shutdown proof separately.
int main(){
 static RawWindow raw;
 static MotionWorkspace motion;
 static FeatureWorkspace features;
 static Workspace events;
 static float r[700],i[700],x[700],y[700],z[700],rr[700],ii[700];
 int n;float fs;
 if(std::scanf("%d %f",&n,&fs)!=2||n<300||n>700||fs!=50.f)return 2;
 for(int k=0;k<n;k++)if(std::scanf("%f %f %f %f %f",r+k,i+k,x+k,y+k,z+k)!=5)return 2;
 const auto t=std::chrono::steady_clock::now();
 if(!raw.prepare(r,i,x,y,z,n,fs)){
  std::printf("{\"valid\":false,\"raw_reason\":%d,\"bpm\":0}\n",int(raw.reason));return 0;
 }
 auto m=motion.correct(raw.red,raw.ir,raw.ax,raw.ay,raw.az,raw.n,fs,rr,ii);
 if(!m.ok||!features.prepare(rr,ii,raw.ax,raw.ay,raw.az,raw.n,fs))return 3;
 auto result=events.evaluate({rr,ii,features.motion,features.morph,features.spectrum,features.autocorrelation,raw.n,fs});
 auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
 std::printf("{\"valid\":true,\"n\":%d,\"offset\":%d,\"model\":%d,\"bpm\":%d,\"reason\":%d,\"quality\":%.9g,\"statistical\":%.9g,\"events\":%d,\"gain_red\":%.9g,\"gain_ir\":%.9g,\"elapsed_ms\":%.3f,\"workspace_bytes\":%zu}\n",raw.n,raw.offset,m.model,result.bpm,int(result.reason),double(result.quality),double(result.statistical),result.events,double(m.gainRed),double(m.gainIr),ms,sizeof raw+sizeof motion+sizeof features+sizeof events+sizeof rr+sizeof ii+sizeof r+sizeof i+sizeof x+sizeof y+sizeof z);
}
