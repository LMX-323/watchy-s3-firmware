#include "event_density_lite.hpp"
#include "../daily_d8b/event_density.hpp"
#include <cstdio>
#include <cmath>
#include <cassert>
using namespace lab;
static float a[6][700],s[2][145];
static d8b::Workspace teacher;
static d8blite::Workspace lite;
int main(){
 int n=0;
 // Prepared windows via stdin. Print aggregate-compatible per-frame diagnostics,
 // not raw input or any data. Use only with synthetic/public test samples.
 while(std::scanf("%d",&n)==1){
  if(n<300||n>700)return 2;
  for(int i=0;i<n;i++)for(int c=0;c<4;c++)if(std::scanf("%f",&a[c][i])!=1)return 2;
  for(int i=0;i<145;i++)for(int c=0;c<2;c++)if(std::scanf("%f",&s[c][i])!=1)return 2;
  auto t=teacher.evaluate({a[0],a[1],a[2],a[3],s[0],s[1],n,50});
  auto l=lite.evaluate({a[0],a[1],a[2],a[3],s[0],s[1],n,50});
  printf("%d %d %d %d %.8g %.8g %.8g %.8g %zu\n",t.bpm,l.bpm,t.events,l.events,t.quality,l.quality,t.statistical,l.statistical,sizeof lite);
 }
}
