#include "student_pipeline.hpp"
#include <cstdio>
#include <chrono>
using namespace lab::d8blite;
// Host runner: only the result and workspace counters; never prints raw input.
int main(){
 static StudentWorkspace w;
 static float r[700],i[700],x[700],y[700],z[700];
 int n;float fs;
 if(std::scanf("%d %f",&n,&fs)!=2||n<300||n>700||fs!=50)return 2;
 for(int k=0;k<n;k++)if(std::scanf("%f %f %f %f %f",r+k,i+k,x+k,y+k,z+k)!=5)return 2;
 const auto t=std::chrono::steady_clock::now();auto p=w.evaluate(r,i,x,y,z,n,fs);
 auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
 std::printf("{\"valid\":%s,\"raw_reason\":%d,\"n\":%d,\"offset\":%d,\"model\":%d,\"bpm\":%d,\"reason\":%d,\"quality\":%.9g,\"statistical\":%.9g,\"events\":%d,\"elapsed_ms\":%.3f,\"workspace_bytes\":%zu,\"phase_bytes\":%zu}\n",p.prepared?"true":"false",int(p.rawReason),p.n,p.offset,int(p.motion.model),p.estimate.bpm,int(p.estimate.reason),double(p.estimate.quality),double(p.estimate.statistical),p.estimate.events,ms,sizeof w,StudentWorkspace::phaseBytes());
 return 0;
}
