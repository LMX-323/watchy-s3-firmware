#include "ppg_d8b_acquisition.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace lab::ppg;
static D8bAcquisition acq;
static lab::d8blite::StudentWorkspace student;
static WristWindow raw;
static Low4kMotion motion;

static void reset(){acq.reset();raw.clear();motion.reset();}
static void fill(float hz,unsigned batchSize,unsigned motionPeriod,bool motionTail=false,bool wrongRaw=false,unsigned motionPhase=0,unsigned motionEnd=14000){
 reset();
 const double period=1000./hz;unsigned nextMotion=motionPhase;
 for(unsigned p=0;p<D8bAcquisition::TargetPairs;){
  const unsigned n=batchSize; // valid hardware batch may straddle target
  const unsigned anchor=unsigned(std::lround(2020+(p+n-1)*period));
  while(nextMotion<=anchor&&nextMotion<=motionEnd){
   assert(acq.addMotion(nextMotion,0,0,1000));
   if(nextMotion>=2020)motion.add(0,0,nextMotion,0,0,1000);
   nextMotion+=motionPeriod;
  }
  for(unsigned j=0;j<n&&p<D8bAcquisition::TargetPairs;j++,p++){
   const double phase=2*3.141592653589793*1.25*p/hz;
   const uint32_t r=uint32_t(70000+350*.425*70000/90000*std::sin(phase));
   const uint32_t i=uint32_t(90000+350*std::sin(phase));
   assert(acq.addPair(r,i,anchor,uint8_t(j),uint8_t(n)));
   assert(raw.add(r+(wrongRaw&&p==17),i));
  }
 }
 if(motionTail){assert(acq.addMotion(nextMotion,0,0,1000));}
}
int main(){
 fill(50.f,1,20);
 auto r=acq.evaluate(student,raw,motion,true,true,true);
 std::printf("nominal %u %u %u %u hz=%.3f\n",unsigned(r.reason),r.bpm,r.ratioMilli,r.referencePct,r.measuredHz);
 assert(r.valid&&r.bpm>=65&&r.bpm<=85&&r.alignedPairs>=490&&std::abs(r.measuredHz-50)<.01f);
 assert(r.ratioMilli>=406&&r.ratioMilli<=440&&r.referencePct!=0);
 assert(acq.evaluate(student,raw,motion,false,true,true).reason==D8bAcqReason::ConfigProof);
 assert(acq.evaluate(student,raw,motion,true,false,true).reason==D8bAcqReason::StopProof);
 assert(acq.evaluate(student,raw,motion,true,true,false).reason==D8bAcqReason::StopProof);
 fill(50.9f,3,40);
 r=acq.evaluate(student,raw,motion,true,true,true);
 std::printf("measured %u %u %u %u hz=%.3f n=%u\n",unsigned(r.reason),r.bpm,r.ratioMilli,r.referencePct,r.measuredHz,r.alignedPairs);
 assert(r.valid&&r.bpm>=65&&r.bpm<=85&&std::abs(r.measuredHz-50.9f)<.02f);
 assert(r.alignedPairs<500); // measured time grid, not assumed pair count
 // Real incomplete edge bracket in this batch/timestamp fixture blocks R only.
 if(r.referencePct)assert(r.ratioMilli>=406&&r.ratioMilli<=440);
 fill(50.f,1,40,false,false,7); // final real motion sample at 11967 ms, not 12000 ms
 r=acq.evaluate(student,raw,motion,true,true,true);
 assert(r.valid&&r.alignedPairs<500&&!r.ratioMilli&&!r.referencePct); // unsupported edge discarded, no R
 fill(50.f,1,40,false,false,0,11800);
 assert(acq.evaluate(student,raw,motion,true,true,true).reason==D8bAcqReason::MotionAlignment);
 fill(50.f,1,20);motion.reset(); // no same-window independent optical motion proof
 r=acq.evaluate(student,raw,motion,true,true,true);
 assert(r.valid&&!r.ratioMilli&&!r.referencePct);
 reset();assert(acq.addMotion(0,0,0,1000));assert(acq.addMotion(60,0,0,1000));
 assert(!acq.addMotion(121,0,0,1000)&&acq.reason()==D8bAcqReason::MotionGap);
 reset();assert(acq.addMotion(100,0,0,1000));assert(!acq.addMotion(99,0,0,1000)&&acq.reason()==D8bAcqReason::MotionClock);
 reset();assert(acq.addMotion(100,0,0,1000));assert(acq.addMotion(100,0,0,1000));
 assert(!acq.addMotion(100,1,0,1000)&&acq.reason()==D8bAcqReason::MotionClock);
 reset();assert(!acq.addMotion(100,4001,0,1000)&&acq.reason()==D8bAcqReason::MotionRange);
 reset();assert(acq.addPair(70000,90000,2020,0,2));assert(!acq.addPair(70000,90000,2040,0,1)&&acq.reason()==D8bAcqReason::OpticalSequence);
 reset();assert(acq.addPair(70000,90000,2020,0,1));assert(!acq.addPair(70000,90000,2130,0,1)&&acq.reason()==D8bAcqReason::OpticalRate);
 reset();assert(!acq.addPair(11999,90000,2020,0,1)&&acq.reason()==D8bAcqReason::Contact);
 reset();assert(!acq.addPair(70000,90000,14001,0,1)&&acq.reason()==D8bAcqReason::OpticalClock);
 fill(50.f,1,20,false,true);
 assert(acq.evaluate(student,raw,motion,true,true,true).reason==D8bAcqReason::OpticalPairMismatch);
 reset();assert(acq.evaluate(student,raw,motion,true,true,true).reason==D8bAcqReason::Incomplete);
 std::printf("PASS D8b acquisition measured FIFO grid, actual XYZ brackets, no raw mismatch/contact/timing gaps, proof gates, raw-only optional R; acquisition bytes=%zu student bytes=%zu\n",sizeof(acq),sizeof(student));
}
