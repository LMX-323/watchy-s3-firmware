#include "motion_lite.hpp"
#include <cstdio>
#if defined(WATCHY_LITE_MOTION_Q5_TEST)
static lab::d8blite::MotionWorkspaceQ5 workspace;
#elif defined(WATCHY_LITE_MOTION_Q6_TEST)
static lab::d8blite::MotionWorkspaceQ6 workspace;
#else
static lab::d8blite::MotionWorkspace workspace;
#endif
static float x[5][700],y[2][700];
int main(){
 int n,model;float fs;if(std::scanf("%d %f %d",&n,&fs,&model)!=3||n<300||n>700||model<1||model>6)return 2;
 for(int i=0;i<n;i++)for(int c=0;c<5;c++)if(std::scanf("%f",&x[c][i])!=1)return 2;
 auto r=workspace.correct(x[0],x[1],x[2],x[3],x[4],n,fs,y[0],y[1],static_cast<lab::d8blite::Design>(model));
 if(!r.ok)return 3;
 std::printf("%u %.9g %.9g %zu\n",unsigned(r.model),r.gainRed,r.gainIr,sizeof workspace);
 for(int i=0;i<n;i++)std::printf("%.9g %.9g\n",y[0][i],y[1][i]);
}
