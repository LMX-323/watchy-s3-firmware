#include "motion_correct.hpp"
#include <cstdio>
#include <cassert>
#include <cmath>
// Batch stdin/stdout replay tool: n fs followed by bandpassed red, IR, aligned XYZ in mg.
// No firmware interface, raw recordings or personal data bundled.
static lab::d8b::MotionWorkspace workspace;
static float x[5][700],y[2][700];
int main(){
 int n;float fs; if(std::scanf("%d %f",&n,&fs)!=2||n<300||n>700)return 2;
 for(int i=0;i<n;i++)for(int c=0;c<5;c++)if(std::scanf("%f",&x[c][i])!=1)return 2;
 auto r=workspace.correct(x[0],x[1],x[2],x[3],x[4],n,fs,y[0],y[1]);
 if(!r.ok)return 3;
 std::printf("%d %.9g %.9g %zu\n",r.model,r.gainRed,r.gainIr,sizeof workspace);
 for(int i=0;i<n;i++)std::printf("%.9g %.9g\n",y[0][i],y[1][i]);
 return 0;
}
