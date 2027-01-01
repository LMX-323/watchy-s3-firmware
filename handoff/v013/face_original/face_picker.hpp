#pragma once
#include "display_preferences.hpp"
namespace lab {
class FacePicker {
 public:
 enum class Mode:uint8_t{Idle,Holding,EntryToast,Preview,Toast};
 enum class Event:uint8_t{Pass,Consume,Tap,Enter,Previous,Next,Apply,Cancel,Dismiss,EntryDismiss};
 static constexpr uint32_t HoldMs=650,PreviewLimitMs=30000,ToastVisibleMs=1000;
 private:
 Mode mode_=Mode::Idle;uint32_t since_=0,last_=0;bool release_=false,toastAck_=false;
 DisplayPreferences saved_{};
 public:
 Mode mode()const{return mode_;}
 bool busy()const{return mode_!=Mode::Idle;}
 bool preview()const{return mode_==Mode::Preview||mode_==Mode::EntryToast;}
 bool toast()const{return mode_==Mode::Toast||mode_==Mode::EntryToast;}
 bool entryToast()const{return mode_==Mode::EntryToast;}
 const DisplayPreferences& saved()const{return saved_;}
 void remember(DisplayPreferences p){saved_=p;}
 static void previous(DisplayPreferences& p){for(unsigned i=0;i<MerchantFaceCount+2;++i)p.cycleFace();}
 Event cancel(){const auto was=mode_;mode_=Mode::Idle;release_=false;toastAck_=false;return (was==Mode::Preview||was==Mode::EntryToast)?Event::Cancel:was==Mode::Toast?Event::Dismiss:Event::Consume;}
 Event route(uint8_t key,uint8_t raw,bool allowed,bool ready,uint32_t now){
  if(mode_==Mode::Idle){if(allowed&&key==2){if(raw==2){mode_=Mode::Holding;since_=now;return Event::Consume;}if(raw!=0)return Event::Consume;}return Event::Pass;}
  if(!allowed)return cancel();
  if(mode_==Mode::Holding){
   if(raw!=2){mode_=Mode::Idle;return raw==0?Event::Tap:Event::Consume;}
   if(uint32_t(now-since_)>=HoldMs&&ready){mode_=Mode::EntryToast;last_=now;release_=true;toastAck_=false;return Event::Enter;}
   if(uint32_t(now-since_)>PreviewLimitMs)return cancel();
   return Event::Consume;
  }
  if(mode_==Mode::EntryToast){
   if(!raw)release_=false;
   if(uint32_t(now-last_)>=PreviewLimitMs)return cancel();
   if(ready&&!toastAck_){toastAck_=true;since_=now;}
   if(toastAck_&&uint32_t(now-since_)>=ToastVisibleMs){mode_=Mode::Preview;last_=now;return Event::EntryDismiss;}
   return Event::Consume;
  }
  if(mode_==Mode::Toast){
   if(ready&&!toastAck_){toastAck_=true;since_=now;}
   if((toastAck_&&uint32_t(now-since_)>=ToastVisibleMs)||uint32_t(now-last_)>=PreviewLimitMs)return cancel();
   return Event::Consume;
  }
  if(uint32_t(now-last_)>=PreviewLimitMs)return cancel();
  if(release_){if(!raw)release_=false;return Event::Consume;}
  if(key==2){return cancel();}
  if(!key||!ready)return Event::Consume;
  last_=now;
  if(key==4)return Event::Previous;
  if(key==8)return Event::Next;
  if(key==1){mode_=Mode::Toast;toastAck_=false;last_=now;return Event::Apply;}
  return Event::Consume;
 }
};
}
