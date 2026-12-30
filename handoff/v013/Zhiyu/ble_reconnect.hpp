#pragma once
#include <cstdint>
#include <atomic>
namespace lab {
// Monotonic pending cancellation; Forget dominates Stop even if the ordinary
// queue is full and multiple UI requests arrive before the host poll.
class BleStopLatch {
 std::atomic<uint8_t> bits_{0};
 public:
 void request(bool forget){bits_.fetch_or(forget?2u:1u);}
 uint8_t take(){return bits_.exchange(0);}
 bool pending()const{return bits_.load()!=0;}
 void clear(){bits_.store(0);}
};

// A host-lifetime policy; no new enrollment, key persistence, controller APIs,
// sleep wakeups or retries after a manual stop. Only after an authorized ANCS Ready.
class BleReconnect {
 public:
  enum class Action:uint8_t {Wait,Attempt,Stop};
  static constexpr uint32_t FirstDelay=3000,SecondDelay=15000,StableMs=60000;
  static constexpr uint8_t Limit=2;
  void reset(){eligible_=wasReady_=waiting_=false;attempts_=0;readyAt_=due_=0;}
  Action observe(uint32_t now,bool wanted,bool trusted,bool ready,bool settled){
    if(!wanted){reset();return Action::Stop;}
    if(ready&&trusted){
      eligible_=true;waiting_=false;
      if(!wasReady_)readyAt_=now;
      if(uint32_t(now-readyAt_)>=StableMs)attempts_=0;
      wasReady_=true;return Action::Wait;
    }
    // A short successful reconnect must not reset the retry budget.
    wasReady_=false;
    if(!settled)return Action::Wait;
    if(!eligible_||!trusted||attempts_>=Limit)return Action::Stop;
    if(!waiting_){waiting_=true;due_=now+(attempts_?SecondDelay:FirstDelay);}
    if(uint32_t(now-due_)>=0x80000000u)return Action::Wait;
    waiting_=false;++attempts_;return Action::Attempt;
  }
  uint8_t attempts()const{return attempts_;}
 private:
  bool eligible_=false,wasReady_=false,waiting_=false;
  uint8_t attempts_=0;
  uint32_t readyAt_=0,due_=0;
};
}
