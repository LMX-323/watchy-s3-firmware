#pragma once
#include <cstddef>
#include <cstdint>
namespace lab { namespace ppgcap {
// Engineering trace only. Never included in normal firmware and never retained.
enum class Label:uint8_t{None,Wrist,Fingertip,NoContact,Motion,Cancel};
// Preserve existing USB-state numeric values and append offline lease states.
enum class State:uint8_t{Off,Armed,Recording,Ready,Export,OfflineArmed,OfflineDetached,OfflineFinished};
enum Bits:uint8_t{MotionValid=1,Steady=2,Flush=4,Warming=8,Contact=16,BatchComplete=32,Admitted=64,Quiet=128};
struct Row{
 uint32_t red=0,ir=0;
 uint16_t pollMs=0,segment=0,position=0;
 uint8_t batchIndex=0,batchSize=0,adc=0,flags=0;
};
struct Meta{
 uint16_t count=0,elapsedMs=0,accepted=0,longest=0,resets=0,bpm=0,ratio=0;
 uint8_t failure=0,quality=0,stage=0,timing=0,settlingRestarts=0;
 bool quiet=false,truncated=false,shutdownVerified=false;
 Label label=Label::None;
};
// One row per distinct actual BMA owner timestamp. No interpolation and no
// duplicate cached vector; both clocks are observed relative to session start.
struct MotionRow{int16_t x=0,y=0,z=0;uint16_t sampleMs=0,pollMs=0;};
struct MotionMeta{
 uint16_t count=0,missing=0,invalidTime=0,duplicate=0,nonmonotonic=0,gaps=0,maxGapMs=0;
 bool truncated=false;
};
class Capture{
public:
 static constexpr uint16_t Capacity=1024,MotionCapacity=512;
 static constexpr uint32_t ArmMs=60000,ExportMs=180000,RecordingLeaseMs=20500;
 State state()const{return state_;}
 bool offline()const{return offline_;}
 // Existing awake loop services each lease. No wake source, RTC or persistence.
 // This only vetoes deep sleep while an explicitly authorized offline lease exists.
 bool sleepBlocked()const{return offline_&&state_!=State::Off;}
 const Meta& meta()const{return meta_;} // caller must gate export
 const MotionMeta& motionMeta()const{return motionMeta_;}
 void clear(){
   // Bound all privacy wipes to the previously written region.
   volatile uint8_t* p=reinterpret_cast<volatile uint8_t*>(rows_);
   for(size_t i=0;i<size_t(meta_.count)*sizeof(Row);++i)p[i]=0;
   volatile uint8_t* m=reinterpret_cast<volatile uint8_t*>(motionRows_);
   for(size_t i=0;i<size_t(motionMeta_.count)*sizeof(MotionRow);++i)m[i]=0;
   motionMeta_={};motionSeen_=motionExport_=false;lastMotion_=0;
   meta_={};state_=State::Off;stamp_=0;segment_=0;offline_=reconnected_=false;
#ifdef WATCHY_PPG_BATCH
   batch_=batchWired_=false;
#endif
 }
 void service(uint32_t now,bool usb){
   if(state_==State::Off)return;
#ifdef WATCHY_PPG_BATCH
   if(batch_){const uint32_t age=now-stamp_;if(usb!=batchWired_){clear();return;}
     if(state_==State::Recording&&age>=RecordingLeaseMs){clear();return;}
     if(state_==State::OfflineDetached&&age>=ArmMs){clear();return;}
     if(state_==State::OfflineFinished)state_=State::Ready;
     if(state_==State::Ready&&age>=ExportMs)clear();return;
   }
#endif
   if(!offline_){
     // Preserve the original USB-only lifecycle exactly.
     if(!usb||(state_==State::Armed&&uint32_t(now-stamp_)>=ArmMs)||
        ((state_==State::Ready||state_==State::Export)&&uint32_t(now-stamp_)>=ExportMs))clear();
     return;
   }
   const uint32_t age=now-stamp_;
   switch(state_){
   case State::OfflineArmed:
     if(age>=ArmMs){clear();return;}
     if(!usb)state_=State::OfflineDetached; // arm deadline does NOT extend on detach
     return;
   case State::OfflineDetached:
     if(usb||age>=ArmMs)clear(); // early reconnect revokes
     return;
   case State::Recording:
     // Existing PPG runtime owns the 20-second optical deadline. This independent
     // RAM lease expires shortly after it even if the terminal callback is absent.
     if(usb||age>=RecordingLeaseMs)clear();
     return;
   case State::OfflineFinished:
     // Terminal readback must be followed by an observed detached state;
     // a reconnect before that observation cannot authorize export.
     if(usb||age>=ExportMs){clear();return;}
     state_=State::Ready;return;
   case State::Ready:
   case State::Export:
     if(age>=ExportMs||(!usb&&reconnected_)){clear();return;}
     if(usb)reconnected_=true;
     return;
   default:clear();return;
   }
 }
 bool arm(Label label,uint32_t now,bool usb,bool permitted){
   service(now,usb);
   if(!usb||!permitted||label==Label::None||label>Label::Cancel||state_==State::Recording)return false;
   clear();meta_.label=label;state_=State::Armed;stamp_=now;return true;
 }
 bool armOffline(Label label,uint32_t now,bool usb,bool permitted){
   service(now,usb);
   if(!usb||!permitted||label==Label::None||label>Label::Cancel||state_==State::Recording)return false;
   clear();meta_.label=label;state_=State::OfflineArmed;stamp_=now;offline_=true;return true;
 }
#ifdef WATCHY_PPG_BATCH
 // Only the separately authorized batch scheduler may call this. Reuse the
 // existing manual start, raw sampling and verified shutdown lifecycle.
 bool armBatchTrial(uint32_t now,bool wired){if(state_==State::Recording)return false;clear();meta_.label=Label::Wrist;offline_=batch_=true;batchWired_=wired;stamp_=now;state_=State::OfflineDetached;return true;}
 bool batchReady()const{return batch_&&meta_.shutdownVerified&&(state_==State::Ready||state_==State::OfflineFinished);}
 bool batchRow(unsigned i,Row&v)const{if(!batchReady()||i>=meta_.count)return false;v=rows_[i];return true;}
 bool batchMotionRow(unsigned i,MotionRow&v)const{if(!batchReady()||i>=motionMeta_.count)return false;v=motionRows_[i];return true;}
#endif
 void begin(uint32_t now,bool manual){
   const bool armed=offline_?state_==State::OfflineDetached:state_==State::Armed;
   if(!manual||!armed||uint32_t(now-stamp_)>=ArmMs){clear();return;}
   state_=State::Recording;stamp_=now;segment_=0;
 }
 void motionBreak(){if(state_==State::Recording&&segment_<UINT16_MAX)++segment_;}
 // Diagnostic-only offline mode, using the existing motionRead result. The
 // owner may return its cached sample repeatedly; do not store duplicates.
 void addMotion(uint32_t now,bool read,bool validTime,uint32_t at,int16_t x,int16_t y,int16_t z){
   if(!offline_||state_!=State::Recording)return;
   if(!read){inc(motionMeta_.missing);return;}
   const uint32_t poll=now-stamp_,sample=at-stamp_;
   if(!validTime||poll>=20000||sample>=20000){inc(motionMeta_.invalidTime);return;}
   if(motionSeen_){
     if(sample==lastMotion_){inc(motionMeta_.duplicate);return;}
     if(sample<lastMotion_){inc(motionMeta_.nonmonotonic);return;}
     const auto gap=uint16_t(sample-lastMotion_);
     if(gap>60)inc(motionMeta_.gaps);
     if(gap>motionMeta_.maxGapMs)motionMeta_.maxGapMs=gap;
   }
   lastMotion_=uint16_t(sample);motionSeen_=true;
   if(motionMeta_.count>=MotionCapacity){motionMeta_.truncated=true;return;}
   motionRows_[motionMeta_.count++]={x,y,z,uint16_t(sample),uint16_t(poll)};
 }

 uint16_t add(uint32_t red,uint32_t ir,uint32_t now,uint8_t j,uint8_t n,uint8_t adc,uint8_t flags){
   if(state_!=State::Recording)return UINT16_MAX;
   if(meta_.count>=Capacity||uint32_t(now-stamp_)>=20000){meta_.truncated=true;return UINT16_MAX;}
   const uint16_t i=meta_.count++;
   rows_[i]={red,ir,uint16_t(now-stamp_),segment_,0,j,n,adc,flags};
   return i;
 }
 void complete(uint16_t i){if(state_==State::Recording&&i<meta_.count)rows_[i].flags|=BatchComplete;}
 void admitted(uint16_t i,uint16_t position,bool quiet){
   if(state_==State::Recording&&i<meta_.count){rows_[i].position=position;rows_[i].flags|=Admitted;if(quiet)rows_[i].flags|=Quiet;}
 }
 void finish(uint32_t now,bool shutdown,Meta end){
   if(state_!=State::Recording)return;
   if(!shutdown){clear();return;}
   end.label=meta_.label;end.count=meta_.count;end.truncated=meta_.truncated;
   end.elapsedMs=uint16_t(uint32_t(now-stamp_)>UINT16_MAX?UINT16_MAX:uint32_t(now-stamp_));
   end.shutdownVerified=true;meta_=end;state_=offline_?State::OfflineFinished:State::Ready;stamp_=now;
 }
 bool beginExport(uint32_t now,bool usb,bool idle){
   service(now,usb);
   if(!usb||!idle||(state_!=State::Ready&&state_!=State::Export)||!meta_.shutdownVerified||(offline_&&!reconnected_))return false;
   state_=State::Export;return true;
 }
 bool row(uint16_t i,Row& out,uint32_t now,bool usb,bool idle){
   service(now,usb);
   if(!usb||!idle||state_!=State::Export||!meta_.shutdownVerified||i>=meta_.count||(offline_&&!reconnected_))return false;
   out=rows_[i];return true;
 }
 bool beginMotionExport(uint32_t now,bool usb,bool idle){
   service(now,usb);
   if(!usb||!idle||!offline_||!reconnected_||state_!=State::Export||!meta_.shutdownVerified)return false;
   motionExport_=true;return true;
 }
 bool motionRow(uint16_t i,MotionRow& out,uint32_t now,bool usb,bool idle){
   service(now,usb);
   if(!usb||!idle||!offline_||!reconnected_||!motionExport_||state_!=State::Export||!meta_.shutdownVerified||i>=motionMeta_.count)return false;
   out=motionRows_[i];return true;
 }
private:
 static void inc(uint16_t& n){if(n<UINT16_MAX)++n;}
 Row rows_[Capacity]{};
 MotionRow motionRows_[MotionCapacity]{};
 MotionMeta motionMeta_{};uint16_t lastMotion_=0;bool motionSeen_=false,motionExport_=false;
 Meta meta_{};State state_=State::Off;uint32_t stamp_=0;uint16_t segment_=0;bool offline_=false,reconnected_=false;
#ifdef WATCHY_PPG_BATCH
 bool batch_=false,batchWired_=false;
#endif
};
static_assert(sizeof(Row)<=20&&sizeof(MotionRow)<=10&&sizeof(Capture)<25800,"bounded volatile capture budget");
}}
