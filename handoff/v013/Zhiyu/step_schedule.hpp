#pragma once
#include <stdint.h>
namespace lab {
// OFF is default and cold-reset fallback. 1/5/15 = minutes between bounded
// 8s bursts. Continuous is a deliberately separate explicit resource policy.
enum class StepMode:uint8_t {Off=0,Every1=1,Every5=5,Every15=15,Every5Unknown=105,Every15Unknown=115,Continuous=255};
inline bool stepModeAllowed(uint8_t m){return m==0||m==1||m==5||m==15||m==105||m==115||m==255;}
inline bool stepClockValid(uint64_t epoch){return epoch>=1735689600ULL&&epoch<4102444800ULL;}
// Version 2: invalidate the previous estimator's authorization and schedule.
// Explicit opt-in and a fresh verified manual session are required after upgrade.
constexpr uint32_t StepScheduleMagic=0x53534232u;
struct StepScheduleJournal {uint32_t magic,mode,lastMinute,checked;};
inline uint32_t stepScheduleChecksum(uint32_t mode,uint32_t at){return ((0x524713b2u^mode)*16777619u^at)*16777619u;}
class StepSchedule {
 StepMode mode_=StepMode::Off;uint32_t lastMinute_=0;
 public:
 StepMode mode()const{return mode_;}bool enabled()const{return mode_!=StepMode::Off;}bool continuous()const{return mode_==StepMode::Continuous;}
 bool permitsUnknown()const{return mode_==StepMode::Every5Unknown||mode_==StepMode::Every15Unknown;}
 uint8_t minutes()const{return continuous()?0:uint8_t(mode_)%100;}
 bool choose(StepMode m,bool verified,uint64_t epoch){
  if(!stepModeAllowed(uint8_t(m))|| (m!=StepMode::Off&&(!verified||!stepClockValid(epoch))))return false;
  mode_=m;lastMinute_=0;return true;
 }
 void off(){mode_=StepMode::Off;lastMinute_=0;}
 bool due(uint64_t epoch)const{
  if(!enabled()||!stepClockValid(epoch))return false;
  const uint32_t min=uint32_t(epoch/60);
  if(lastMinute_>min)return false; // rollback no repeated bursts
  if(continuous())return true;
  return !lastMinute_||min-lastMinute_>=minutes();
 }
 void attempted(uint64_t epoch){if(stepClockValid(epoch))lastMinute_=uint32_t(epoch/60);}
 StepScheduleJournal journal()const{const uint32_t m=uint8_t(mode_);return {StepScheduleMagic,m,lastMinute_,stepScheduleChecksum(m,lastMinute_)};}
 void restore(const StepScheduleJournal& j,bool trusted,uint64_t epoch){
  off();if(!trusted||!stepClockValid(epoch)||j.magic!=StepScheduleMagic||j.mode>255||!stepModeAllowed(uint8_t(j.mode))||j.checked!=stepScheduleChecksum(j.mode,j.lastMinute)||j.lastMinute>epoch/60)return;
  mode_=StepMode(uint8_t(j.mode));lastMinute_=j.lastMinute;
 }
};
}
