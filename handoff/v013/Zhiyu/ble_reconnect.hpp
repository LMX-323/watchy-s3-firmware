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

// A monotonically changing transport generation. Single host writer; UI only
// compares the atomic generation. No payload or peer identity stored.
// Separate from preview permission generation; a down/up cycle cannot be hidden
// by the overwrite queue containing only the most recent Ready snapshot.
class BleLinkEpoch {
 std::atomic<uint32_t> generation_{0};
 bool ready_=false;
 public:
 uint32_t current()const{return generation_.load();}
 void observe(bool ready){if(ready!=ready_){ready_=ready;generation_.fetch_add(1u);}}
 void invalidate(){ready_=false;generation_.fetch_add(1u);}
 bool fresh(uint32_t observed)const{return observed==current();}
};

// A host-lifetime policy; no new enrollment, key persistence, controller APIs,
// sleep wakeups or retries after a manual stop. Only after an authorized ANCS Ready.
class BleReconnect {
 public:
  enum class Action:uint8_t {Wait,Attempt,Stop};
  enum class Reason:uint8_t {None,Manual,NeverReady,TrustLost,Exhausted};
  static constexpr uint32_t FirstDelay=3000,SecondDelay=15000,StableMs=60000;
  static constexpr uint8_t Limit=2;
  void reset(){eligible_=wasReady_=waiting_=revoked_=false;attempts_=0;readyAt_=due_=0;reason_=Reason::None;}
  Action observe(uint32_t now,bool wanted,bool trusted,bool ready,bool settled){
    if(!wanted){reset();reason_=Reason::Manual;return Action::Stop;}
    if(eligible_&&!trusted){revoked_=true;waiting_=false;}
    if(revoked_){if(!settled)return Action::Wait;reason_=Reason::TrustLost;return Action::Stop;}
    if(ready&&trusted){
      eligible_=true;waiting_=false;reason_=Reason::None;
      if(!wasReady_)readyAt_=now;
      if(uint32_t(now-readyAt_)>=StableMs)attempts_=0;
      wasReady_=true;return Action::Wait;
    }
    // A short successful reconnect must not reset the retry budget.
    wasReady_=false;
    if(!settled){waiting_=false;return Action::Wait;}
    if(!eligible_||!trusted){reason_=Reason::NeverReady;return Action::Stop;}
    if(attempts_>=Limit){reason_=Reason::Exhausted;return Action::Stop;}
    if(!waiting_){waiting_=true;due_=now+(attempts_?SecondDelay:FirstDelay);}
    if(uint32_t(now-due_)>=0x80000000u)return Action::Wait;
    waiting_=false;++attempts_;return Action::Attempt;
  }
  uint8_t attempts()const{return attempts_;}
  Reason reason()const{return reason_;}
 private:
  bool eligible_=false,wasReady_=false,waiting_=false,revoked_=false;
  Reason reason_=Reason::None;
  uint8_t attempts_=0;
  uint32_t readyAt_=0,due_=0;
};
}
