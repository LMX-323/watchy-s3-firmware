#pragma once
#include <cstddef>
#include <cstdint>
namespace lab { namespace ppgcap {
// Engineering trace only. Never included in normal firmware and never retained.
enum class Label:uint8_t{None,Wrist,Fingertip,NoContact,Motion,Cancel};
enum class State:uint8_t{Off,Armed,Recording,Ready,Export};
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
class Capture{
public:
 static constexpr uint16_t Capacity=1024;
 static constexpr uint32_t ArmMs=60000,ExportMs=180000;
 State state()const{return state_;}
 const Meta& meta()const{return meta_;} // caller must gate export
 void clear(){
   // Bound all privacy wipes to the previously written region.
   volatile uint8_t* p=reinterpret_cast<volatile uint8_t*>(rows_);
   for(size_t i=0;i<size_t(meta_.count)*sizeof(Row);++i)p[i]=0;
   meta_={};state_=State::Off;stamp_=0;segment_=0;
 }
 void service(uint32_t now,bool usb){
   if(state_==State::Off)return;
   if(!usb||(state_==State::Armed&&uint32_t(now-stamp_)>=ArmMs)||
      ((state_==State::Ready||state_==State::Export)&&uint32_t(now-stamp_)>=ExportMs))clear();
 }
 bool arm(Label label,uint32_t now,bool usb,bool permitted){
   service(now,usb);
   if(!usb||!permitted||label==Label::None||label>Label::Cancel||state_==State::Recording)return false;
   clear();meta_.label=label;state_=State::Armed;stamp_=now;return true;
 }
 void begin(uint32_t now,bool manual){
   if(!manual||state_!=State::Armed||uint32_t(now-stamp_)>=ArmMs){clear();return;}
   state_=State::Recording;stamp_=now;segment_=0;
 }
 void motionBreak(){if(state_==State::Recording&&segment_<UINT16_MAX)++segment_;}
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
   end.shutdownVerified=true;meta_=end;state_=State::Ready;stamp_=now;
 }
 bool beginExport(uint32_t now,bool usb,bool idle){
   service(now,usb);
   if(!usb||!idle||(state_!=State::Ready&&state_!=State::Export)||!meta_.shutdownVerified)return false;
   state_=State::Export;return true;
 }
 bool row(uint16_t i,Row& out,uint32_t now,bool usb,bool idle){
   service(now,usb);
   if(!usb||!idle||state_!=State::Export||!meta_.shutdownVerified||i>=meta_.count)return false;
   out=rows_[i];return true;
 }
private:
 Row rows_[Capacity]{};
 Meta meta_{};State state_=State::Off;uint32_t stamp_=0;uint16_t segment_=0;
};
static_assert(sizeof(Row)<=20&&sizeof(Capture)<20600,"bounded volatile capture budget");
}}
