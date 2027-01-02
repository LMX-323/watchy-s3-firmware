#pragma once
// Research-only, NO daily runtime activation and no clinical output.
// Sequential phase storage avoids keeping D2/D5/event workspaces alive together.
// Input raw ADC/XYZ arrays remain unchanged; no corrected trace enters R.
#include "raw_window_lite.hpp"
#include "motion_lite.hpp"
#include "prepared_features_lite.hpp"
#include "event_density_lite.hpp"
#include <new>
#include <type_traits>
namespace lab { namespace d8blite {
struct StudentResult {
 bool prepared=false;
 RawReason rawReason=RawReason::Invalid;
 int n=0,offset=0;
 MotionResult motion{};
 Result estimate{};
};
class StudentWorkspace {
 struct FeaturesEvents{FeatureWorkspace features;Workspace events;};
 static constexpr size_t PhaseSize=sizeof(MotionWorkspace)>sizeof(FeaturesEvents)?sizeof(MotionWorkspace):sizeof(FeaturesEvents);
 static constexpr size_t PhaseAlign=alignof(MotionWorkspace)>alignof(FeaturesEvents)?alignof(MotionWorkspace):alignof(FeaturesEvents);
 typename std::aligned_storage<PhaseSize,PhaseAlign>::type phase_;
 RawWindow raw_;
 float correctedRed_[700]{},correctedIr_[700]{};
public:
 static constexpr size_t phaseBytes(){return PhaseSize;}
 // No private pulse/acceleration HR copy remains in the long-lived workspace
 // after the hardware owner takes the aggregate result. No new allocation.
 void scrub(){
   auto clear=[](void* v,size_t n){auto p=static_cast<volatile unsigned char*>(v);while(n--)*p++=0;};
   clear(&phase_,sizeof phase_);
   clear(raw_.red,sizeof raw_.red);clear(raw_.ir,sizeof raw_.ir);clear(raw_.tmp,sizeof raw_.tmp);
   raw_.ax=raw_.ay=raw_.az=nullptr;raw_.offset=raw_.n=0;raw_.reason=RawReason::Invalid;
   clear(correctedRed_,sizeof correctedRed_);clear(correctedIr_,sizeof correctedIr_);
 }
 StudentResult evaluate(const float*r,const float*i,const float*x,const float*y,const float*z,int n,float fs){
  StudentResult out{};
  if(!raw_.prepare(r,i,x,y,z,n,fs)){out.rawReason=raw_.reason;return out;}
  out.rawReason=raw_.reason;out.offset=raw_.offset;out.n=raw_.n;
  auto motion=new(&phase_) MotionWorkspace{};
  out.motion=motion->correct(raw_.red,raw_.ir,raw_.ax,raw_.ay,raw_.az,raw_.n,fs,correctedRed_,correctedIr_);
  motion->~MotionWorkspace();
  if(!out.motion.ok)return out;
  auto p=new(&phase_) FeaturesEvents{};
  if(p->features.prepare(correctedRed_,correctedIr_,raw_.ax,raw_.ay,raw_.az,raw_.n,fs)){
    out.prepared=true;
    out.estimate=p->events.evaluate({correctedRed_,correctedIr_,p->features.motion,p->features.morph,p->features.spectrum,p->features.autocorrelation,raw_.n,fs});
  }
  p->~FeaturesEvents();return out;
 }
};
static_assert(sizeof(StudentWorkspace)<=44000,"bounded research student workspace");
}}
