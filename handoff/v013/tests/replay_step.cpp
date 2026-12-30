#include "step_estimator.hpp"
#include <cstdio>
#include <cassert>
#include <cstdint>
int main(int argc,char**argv){for(int a=1;a<argc;++a){FILE*f=fopen(argv[a],"r");assert(f);char line[128];assert(fgets(line,sizeof line,f));lab::StepEstimator d;uint32_t count=0,frames=0,ms;int x,y,z,baseline;while(fgets(line,sizeof line,f)){assert(sscanf(line,"%u,%d,%d,%d,%d",&ms,&x,&y,&z,&baseline)==5);assert(x>=INT16_MIN&&x<=INT16_MAX&&y>=INT16_MIN&&y<=INT16_MAX&&z>=INT16_MIN&&z<=INT16_MAX);count+=d.sample(ms,int16_t(x),int16_t(y),int16_t(z));frames++;}fclose(f);printf("%s: %u samples, computed %u steps\n",argv[a],frames,count);}}
