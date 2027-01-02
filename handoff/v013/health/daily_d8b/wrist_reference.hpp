#pragma once
// Candidate integration only; the D8b path is not activated by this header.
// The HR estimator operates on motion-corrected normalized channels. Optical
// R must be calculated from independently gated original physical pairs in
// the SAME contiguous window, never from those corrected HR inputs.
#include "event_density.hpp"
#include "../../Zhiyu/ppg_quality.hpp"
#include "../../Zhiyu/ppg_motion_gate.hpp"
namespace lab { namespace d8b {
// Only call after real configuration readback and confirmed sensor shutdown.
// The raw window/accelerometer evidence must be from this exact accepted
// D8b interval. An insufficient raw window returns unavailable.
inline spo2ref::Result wristReference(const Result& heart,
  const ppg::WristWindow& originalPairs,const ppg::Low4kMotion& motion,
  bool sameWindow,bool configVerified,bool shutdownVerified){
 if(heart.reason!=Reason::Accepted||heart.bpm<40||heart.bpm>200||
    !sameWindow||!configVerified||!shutdownVerified)return {};
 const auto optical=originalPairs.wristOpticalCandidate(uint16_t(heart.bpm));
 if(!optical.valid||!motion.independent(optical.bpm,false))return {};
 // A nonzero percentage is still an uncalibrated wrist REFERENCE ONLY.
 return originalPairs.oxygenReference(optical.bpm,optical.ratioMilli);
}
}}
