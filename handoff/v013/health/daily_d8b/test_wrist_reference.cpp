#include "wrist_reference.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>
using namespace lab;
int main(){
 ppg::WristWindow w;
 ppg::Low4kMotion motion;
 for(unsigned i=0;i<500;++i){
  const double a=std::sin(i/50.*2*3.141592653589793*1.25);
  assert(w.add(uint32_t(70000+250*a),uint32_t(90000+750*a)));
 }
 for(unsigned i=1;i<=250;++i)motion.add(0,0,i*40u,0,0,1000);
 d8b::Result hr{};hr.reason=d8b::Reason::Accepted;hr.bpm=75;
 const auto ref=d8b::wristReference(hr,w,motion,true,true,true);
 assert(ref.ratioMilli>=406&&ref.ratioMilli<=440&&ref.referencePct==96);
 assert(!d8b::wristReference(hr,w,motion,false,true,true).ratioMilli);
 assert(!d8b::wristReference(hr,w,motion,true,false,true).ratioMilli);
 assert(!d8b::wristReference(hr,w,motion,true,true,false).ratioMilli);
 hr.bpm=135;assert(!d8b::wristReference(hr,w,motion,true,true,true).ratioMilli);
 hr.bpm=75;hr.reason=d8b::Reason::Confidence;assert(!d8b::wristReference(hr,w,motion,true,true,true).ratioMilli);
 hr.reason=d8b::Reason::Accepted;
 ppg::WristWindow flat;
 for(unsigned i=0;i<500;++i)assert(flat.add(70000,90000));
 assert(!d8b::wristReference(hr,flat,motion,true,true,true).ratioMilli);
 motion.reset();assert(!d8b::wristReference(hr,w,motion,true,true,true).ratioMilli);
 std::puts("PASS D8b candidate raw-wrist reference: independent paired optical gate, same-window/config/stop, motion, HR agreement, no corrected-wave R");
}
