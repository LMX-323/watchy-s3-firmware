#include "prepared_features.hpp"
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <cassert>
static lab::d8b::FeatureWorkspace workspace;
static float input[5][lab::d8b::MaxN],filtered[lab::d8b::MaxN];
static double scratch[lab::d8b::MaxN+30];
int main(){
 int n;if(!(std::cin>>n)||n<300||n>1024)return 1;
 for(int k=0;k<n;k++)for(auto &a:input)if(!(std::cin>>a[k]))return 1;
 if(!workspace.prepare(input[0],input[1],input[2],input[3],input[4],n,50.f))return 2;
 if(!lab::d8b::bandpass(input[2],filtered,n,50.f,scratch))return 3;
 std::cout<<std::setprecision(10);
 for(int k=0;k<n;k++)std::cout<<workspace.motion[k]<<" "<<workspace.morph[k]<<" "<<filtered[k]<<"\n";
 for(int k=0;k<145;k++)std::cout<<workspace.spectrum[k]<<" "<<workspace.autocorrelation[k]<<"\n";
 std::cerr<<"workspace="<<sizeof(workspace)<<" bytes\n";
 return 0;
}
