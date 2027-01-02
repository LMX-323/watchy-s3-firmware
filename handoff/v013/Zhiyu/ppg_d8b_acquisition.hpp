#pragma once
// Daily D8B-lite bridge: contiguous FIFO owner evidence only.
// Actual acquisition is in PpgRuntime; this class never touches sensors,
// sleeps, starts timers, publishes, or changes raw optical R/SpO2.
// Interpolation is solely for HR estimation at the student's fixed 50Hz grid.
#include "ppg_quality.hpp"
#include "ppg_motion_gate.hpp"
#include "d8b_lite/student_pipeline.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>

namespace lab { namespace ppg {
enum class D8bAcqReason:uint8_t {
 None, Contact, MotionRange, MotionClock, MotionGap, MotionCapacity,
 OpticalClock, OpticalSequence, OpticalRate, OpticalPairMismatch,
 Incomplete, StopProof, ConfigProof, MotionAlignment, StudentReject, Accepted
};
struct D8bMeasureResult {
 bool valid=false;
 uint16_t bpm=0,ratioMilli=0,alignedPairs=0;
 uint8_t referencePct=0;
 D8bAcqReason reason=D8bAcqReason::None;
 float measuredHz=0;
};
class D8bAcquisition {
 struct MotionPoint {uint16_t ms;int16_t xyz[3];};
public:
 static constexpr uint16_t TargetPairs=500;
 static constexpr uint16_t MaxAligned=540;
 static constexpr uint16_t MotionCapacity=560;
 static constexpr uint32_t SessionLimitMs=14000;
 void reset(){
  pairs_=motionN_=0;firstAnchor_=lastAnchor_=firstOrdinal_=lastOrdinal_=0;
  batchN_=batchJ_=0;failure_=D8bAcqReason::None;rawHash_=FnvOffset;
  // Session traces are transient only; clear once the owning driver finishes.
  for(auto& a:motion_)a={};
  for(auto& a:aligned_)std::fill(a,a+MaxAligned,0.f);
 }
 size_t count()const{return pairs_;}
 D8bAcqReason reason()const{return failure_;}
 bool addMotion(uint32_t sessionMs,int16_t x,int16_t y,int16_t z){
  if(failure_!=D8bAcqReason::None)return false;
  if(sessionMs>SessionLimitMs)return fail(D8bAcqReason::MotionClock);
  if(std::abs(int(x))>4000||std::abs(int(y))>4000||std::abs(int(z))>4000)
   return fail(D8bAcqReason::MotionRange);
  if(motionN_){
   auto& last=motion_[motionN_-1];
   if(sessionMs==last.ms){
    if(last.xyz[0]==x&&last.xyz[1]==y&&last.xyz[2]==z)return true; // same actual cached read, no new sample
    return fail(D8bAcqReason::MotionClock);
   }
   if(sessionMs<last.ms)return fail(D8bAcqReason::MotionClock);
   if(sessionMs-last.ms>60u)return fail(D8bAcqReason::MotionGap);
  }
  // Before the first accepted optical pair, retain only real bracket pre-roll.
  // Warm-up points are never used in the optical estimate.
  if(!pairs_&&motionN_>=4){for(int k=0;k<3;k++)motion_[k]=motion_[k+1];motionN_=3;}
  if(motionN_>=MotionCapacity)return fail(D8bAcqReason::MotionCapacity);
  motion_[motionN_++]={uint16_t(sessionMs),{x,y,z}};
  return true;
 }
 // Every optical FIFO pair is admitted in order only after owner verifies
 // status, pointers, no-overflow, drain and warmup. PollMs is the relative
 // hardware FIFO-drain observation time, not a claimed exact conversion time.
 // If 500 falls partway through a fully drained batch, it is legal to finish
 // there; the final anchor still describes the newest observed FIFO pair.
 bool addPair(uint32_t red,uint32_t ir,uint32_t sessionPollMs,uint8_t j,uint8_t batchCount){
  if(failure_!=D8bAcqReason::None)return false;
  if(pairs_>=TargetPairs||!batchCount||batchCount>6||j>=batchCount)
   return fail(D8bAcqReason::OpticalSequence);
  if(red<12000||ir<12000||red>240000||ir>240000)return fail(D8bAcqReason::Contact);
  if(sessionPollMs>SessionLimitMs||sessionPollMs<2000u)return fail(D8bAcqReason::OpticalClock);
  if(j==0){
   if(pairs_&&batchJ_!=batchN_)return fail(D8bAcqReason::OpticalSequence);
   const unsigned newest=pairs_+batchCount-1;
   if(!pairs_){firstAnchor_=uint16_t(sessionPollMs);firstOrdinal_=uint16_t(newest);}
   else {
    if(sessionPollMs<=lastAnchor_||newest<=lastOrdinal_)return fail(D8bAcqReason::OpticalClock);
    // A bounded poll-phase uncertainty is unavoidable without MAX30102
    // hardware conversion timestamps. Reject count/time inconsistency both
    // locally and cumulatively; do not stitch over lost admission batches.
    if(!consistent(newest-lastOrdinal_,sessionPollMs-lastAnchor_)||
       !consistent(newest-firstOrdinal_,sessionPollMs-firstAnchor_))
     return fail(D8bAcqReason::OpticalRate);
   }
   lastAnchor_=uint16_t(sessionPollMs);lastOrdinal_=uint16_t(newest);
   batchN_=batchCount;batchJ_=0;
  } else if(j!=batchJ_||batchN_!=batchCount||sessionPollMs!=lastAnchor_)
   return fail(D8bAcqReason::OpticalSequence);
  ++batchJ_;++pairs_;rawHash_=hashPair(rawHash_,red,ir);return true;
 }
 // All raw data comes from the original owner window, not a duplicate
 // normalized or reconstructed optical recording. Runtime must stop both
 // physical owners before calling; false proof never invokes an estimator.
 D8bMeasureResult evaluate(d8blite::StudentWorkspace& student,const WristWindow& original,
                          const Low4kMotion& motion,bool configVerified,bool opticalStopped,bool motionStopped){
  D8bMeasureResult out{};
  out.reason=failure_;
  if(failure_!=D8bAcqReason::None)return out;
  if(!opticalStopped||!motionStopped){out.reason=D8bAcqReason::StopProof;return out;}
  if(!configVerified){out.reason=D8bAcqReason::ConfigProof;return out;}
  if(pairs_!=TargetPairs||original.count()!=TargetPairs||lastOrdinal_<=firstOrdinal_||lastAnchor_<=firstAnchor_){out.reason=D8bAcqReason::Incomplete;return out;}
  uint32_t hash=FnvOffset;
  for(unsigned k=0;k<TargetPairs;k++){
   const auto r=original.redAt(k),i=original.irAt(k);
   if(r<12000||i<12000||r>240000||i>240000){out.reason=D8bAcqReason::Contact;return out;}
   hash=hashPair(hash,r,i);
  }
  if(hash!=rawHash_){out.reason=D8bAcqReason::OpticalPairMismatch;return out;}
  const float period=float(lastAnchor_-firstAnchor_)/float(lastOrdinal_-firstOrdinal_);
  out.measuredHz=1000.f/period;
  if(!std::isfinite(out.measuredHz)||out.measuredHz<47.f||out.measuredHz>53.f){
   out.reason=D8bAcqReason::OpticalRate;return out;
  }
  // Infer one contiguous conversion clock from FIFO ordinals. Interpolation
  // then uses that measured period, not fixed 20ms per pair or duplicate
  // polling timestamps. This cannot recover a missing conversion or infer
  // the exact absolute ADC conversion phase; jitter is bounded above.
  const float opticalStart=float(firstAnchor_)-float(firstOrdinal_)*period;
  const float opticalEnd=opticalStart+(TargetPairs-1)*period;
  if(motionN_<2||opticalStart<0||opticalEnd>SessionLimitMs){
   out.reason=D8bAcqReason::MotionAlignment;return out;
  }
  const float first=float(motion_[0].ms),last=float(motion_[motionN_-1].ms);
  const float trimFront=std::max(0.f,first-opticalStart),trimBack=std::max(0.f,opticalEnd-last);
  // Missing a bracket by more than one maximum motion interval is not
  // repaired. Short unsupported edge intervals are discarded, not filled.
  if(trimFront>60.f||trimBack>60.f||last<opticalStart||first>opticalEnd){
   out.reason=D8bAcqReason::MotionAlignment;return out;
  }
  const int start=std::max(0,int(std::ceil(trimFront/20.f)));
  const int end=int(std::floor((std::min(opticalEnd,last)-opticalStart)/20.f));
  const int n=end-start+1;
  if(n<300||n>MaxAligned){out.reason=D8bAcqReason::MotionAlignment;return out;}
  unsigned m=0;
  for(int j=0;j<n;j++){
   const float relative=(start+j)*20.f;
   // Clamp only the exact terminal coordinate against float arithmetic;
   // an actual grid point outside either measured source is a hard failure.
   if(relative<0||relative>(TargetPairs-1)*period+.001f){out.reason=D8bAcqReason::MotionAlignment;return out;}
   const float at=opticalStart+relative;
   while(m+1<motionN_&&motion_[m+1].ms<at)++m;
   if(m+1>=motionN_||at<float(motion_[m].ms)-.001f||at>float(motion_[m+1].ms)+.001f||
     motion_[m+1].ms-motion_[m].ms>60||motion_[m+1].ms<=motion_[m].ms){
     out.reason=D8bAcqReason::MotionAlignment;return out;
   }
   const float q=std::max(0.f,std::min(float(TargetPairs-1),relative/period));
   const unsigned a=unsigned(q),b=std::min<unsigned>(a+1,TargetPairs-1);const float f=q-float(a);
   aligned_[0][j]=float(original.redAt(a))+f*(float(original.redAt(b))-float(original.redAt(a)));
   aligned_[1][j]=float(original.irAt(a))+f*(float(original.irAt(b))-float(original.irAt(a)));
   const float u=std::max(0.f,std::min(1.f,(at-motion_[m].ms)/float(motion_[m+1].ms-motion_[m].ms)));
   for(int c=0;c<3;c++)aligned_[2+c][j]=float(motion_[m].xyz[c])+u*(float(motion_[m+1].xyz[c])-float(motion_[m].xyz[c]));
  }
  out.alignedPairs=uint16_t(n);
  const auto v=student.evaluate(aligned_[0],aligned_[1],aligned_[2],aligned_[3],aligned_[4],n,50.f);
  if(!v.prepared||v.estimate.reason!=d8blite::Reason::Accepted||v.estimate.bpm<35||v.estimate.bpm>185||v.estimate.bpm%5){
   out.reason=D8bAcqReason::StudentReject;return out;
  }
  out.valid=true;out.reason=D8bAcqReason::Accepted;out.bpm=uint16_t(v.estimate.bpm);
  // Oxygen may refer only to the original complete paired window: no motion
  // edge trimming or selected contact subwindow allowed; no resampled R.
  // Requiring the stronger old optical + motion proof also prevents the
  // student's permissive HR correction from granting an optical R.
  if(trimFront==0.f&&trimBack==0.f&&v.offset==0&&v.n==n){
   const auto candidate=original.wristOpticalCandidate(out.bpm);
   if(candidate.valid&&motion.independent(candidate.bpm,false)){
    const auto r=original.oxygenReference(candidate.bpm,candidate.ratioMilli);
    out.ratioMilli=r.ratioMilli;out.referencePct=r.referencePct;
   }
  }
  return out;
 }
private:
 static constexpr uint32_t FnvOffset=2166136261u;
 static uint32_t hashPair(uint32_t h,uint32_t red,uint32_t ir){
  const uint32_t fields[]={red,ir};
  for(unsigned v:fields)for(unsigned i=0;i<4;i++){h^=uint8_t(v>>(8*i));h*=16777619u;}
  return h;
 }
 static bool consistent(unsigned ordinals,unsigned duration){
  return ordinals&&float(duration)>=ordinals*(1000.f/53.f)-30.f&&float(duration)<=ordinals*(1000.f/47.f)+30.f;
 }
 bool fail(D8bAcqReason r){failure_=r;return false;}
 MotionPoint motion_[MotionCapacity]{};
 float aligned_[5][MaxAligned]{};
 uint16_t pairs_=0,motionN_=0,firstAnchor_=0,lastAnchor_=0,firstOrdinal_=0,lastOrdinal_=0;
 uint8_t batchN_=0,batchJ_=0;
 D8bAcqReason failure_=D8bAcqReason::None;
 uint32_t rawHash_=FnvOffset;
};
static_assert(sizeof(D8bAcquisition)<=16000,"bounded D8B-lite acquisition workspace");
}}
