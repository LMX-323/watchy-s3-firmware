#include "wrist_motion_spectrum.hpp"
#include <cassert>
#include <cstdio>
#include <random>
using namespace lab::wrist_motion;
static Sample s[Samples];static Workspace w;static const Eligibility good{true,true,true,true,true};
void make(float heart,float pulse,float motion,float artifact,float mg,unsigned seed=1,float drift=0,bool switchHalf=false){
 std::mt19937 rng(seed);std::normal_distribution<float> noise(0,1.5f);
 for(unsigned i=0;i<Samples;++i){float t=i/Fs,p=std::sin(2*Pi*heart*t+(switchHalf&&i>=Samples/2?2*Pi*0.6f*(t-5):0)),m=std::sin(2*Pi*motion*t);float d=drift*t;
 s[i]={uint32_t(std::lround(85000+p*pulse*0.75f+m*artifact*0.8f+d+noise(rng))),uint32_t(std::lround(120000+p*pulse+m*artifact+d+noise(rng))),int16_t(std::lround(m*mg)),int16_t(std::lround(0.5f*mg*std::cos(2*Pi*motion*t))),1000};}
}
Result check(){return estimate(s,Samples,good,w);}
void valid(float heart){auto r=check();if(r.reason!=Reason::Ok||std::abs(float(r.bpm)-60*heart)>5.0f)std::printf("unexpected reason=%u bpm=%u raw=%f selected=%f score=%f confidence=%f motion=%f\n",unsigned(r.reason),r.bpm,r.rawPeakHz,r.candidateHz,r.score,r.confidence,r.motionMg);assert(r.reason==Reason::Ok&&std::abs(float(r.bpm)-60*heart)<=5.0f);}
int main(){
 static_assert(sizeof(Workspace)<7000,"bounded workspace");unsigned positive=0,negative=0;
 for(float hr:{0.8f,1.05f,1.25f,1.55f,2.0f,2.55f})for(unsigned seed=1;seed<=8;++seed){make(hr,45,0.65f,0,1,seed,20);valid(hr);++positive;}
 // Pulses are weaker than motion artifacts, with distinct frequencies.
 for(float hr:{0.95f,1.2f,1.5f,2.25f})for(float mf:{0.65f,1.85f,2.8f}){if(std::abs(hr-mf)<0.5f)continue;for(unsigned seed=1;seed<=8;++seed){make(hr,45,mf,100,35,seed,10);valid(hr);++positive;assert(check().rawPeakHz!=check().candidateHz);}}
 for(float mf:{0.75f,1.05f,1.3f,1.85f,2.5f})for(unsigned seed=1;seed<=8;++seed){make(mf,0,mf,90,35,seed);assert(check().reason!=Reason::Ok);++negative;make(mf,90,mf,70,35,seed);assert(check().reason!=Reason::Ok);++negative;}
 for(unsigned seed=1;seed<=30;++seed){make(1.2f,0,2.6f,0,1,seed);assert(check().reason!=Reason::Ok);++negative;}
 make(1.2f,45,2.5f,0,0);s[0].red=0;assert(check().reason!=Reason::Ok);++negative;
 make(1.2f,45,2.5f,0,0);s[0].ir=262143;assert(check().reason!=Reason::Ok);++negative;
 make(1.2f,45,2.5f,0,0);s[0].xMg=5000;assert(check().reason!=Reason::Ok);++negative;
 make(1.2f,45,2.5f,0,0,1,0,true);assert(check().reason!=Reason::Ok);++negative;
 // Opposite phase or disagreeing colors, abrupt contact displacement, and broad motion.
 make(1.2f,45,2.5f,0,0);for(unsigned i=0;i<Samples;++i)s[i].red=uint32_t(170000)-s[i].red;assert(check().reason!=Reason::Ok);++negative;
 make(1.2f,45,2.5f,0,0);for(unsigned i=0;i<Samples;++i)s[i].red=uint32_t(std::lround(85000+35*std::sin(2*Pi*2.2f*i/Fs)));assert(check().reason!=Reason::Ok);++negative;
 make(1.2f,0,2.5f,0,0);for(unsigned i=Samples/2;i<Samples;++i){s[i].red+=12000;s[i].ir+=18000;}assert(check().reason!=Reason::Ok);++negative;
 make(1.2f,45,2.5f,0,180);assert(check().reason!=Reason::Ok);++negative;
 for(auto mask:{1u,2u,4u,8u,16u}){Eligibility e{!(mask&1),!(mask&2),!(mask&4),!(mask&8),!(mask&16)};assert(estimate(s,Samples,e,w).reason==Reason::Ineligible);++negative;}
 assert(estimate(s,Samples-1,good,w).reason==Reason::Ineligible);++negative;
 std::printf("PASS motion spectrum: %u expected positive, %u expected reject; workspace %zu bytes; synthetic only\n",positive,negative,sizeof w);
}
