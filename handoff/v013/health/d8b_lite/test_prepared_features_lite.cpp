#include "prepared_features_lite.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
static lab::d8blite::FeatureWorkspace workspace;
static float input[5][lab::d8blite::FeatureMaxN];
int main(){
 int n;if(!(std::cin>>n)||n<300||n>lab::d8blite::FeatureMaxN)return 1;
 for(int k=0;k<n;k++)for(auto &a:input)if(!(std::cin>>a[k]))return 1;
 using Clock=std::chrono::steady_clock;
 auto now=Clock::now();
 if(!workspace.prepare(input[0],input[1],input[2],input[3],input[4],n,50.f))return 2;
 auto usec=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-now).count();
 std::cout<<std::setprecision(10);
 for(int k=0;k<n;k++)std::cout<<workspace.motion[k]<<" "<<workspace.morph[k]<<"\n";
 for(int k=0;k<lab::d8blite::FeatureRateN;k++)std::cout<<workspace.spectrum[k]<<" "<<workspace.autocorrelation[k]<<"\n";
 std::cerr<<sizeof(workspace)<<" "<<workspace.ScratchBytes<<" "<<usec<<"\n";
}
