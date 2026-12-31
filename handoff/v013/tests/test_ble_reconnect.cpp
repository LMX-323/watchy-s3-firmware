#include "ble_reconnect.hpp"
#include "watchy_bridge.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using lab::BleReconnect;
using A=BleReconnect::Action;
namespace wb=watchy_bridge;
int main(){
  lab::BleStopLatch latch;
  assert(!latch.pending()&&!latch.take());
  for(unsigned i=0;i<500;++i)latch.request(false);
  latch.request(true);latch.request(false);
  assert(latch.pending()&&(latch.take()&2u)&&!latch.pending());
  latch.request(true);latch.clear();assert(!latch.take());
  BleReconnect p;
  assert(p.observe(0,true,false,false,true)==A::Stop);
  // Trust from a previous enrolled-but-not-Ready session must not enable retry.
  assert(p.observe(0,true,true,false,true)==A::Stop);
  assert(p.observe(0,true,true,true,false)==A::Wait);
  assert(p.observe(100,true,true,false,false)==A::Wait); // drain first
  assert(p.observe(2000,true,true,false,true)==A::Wait);
  assert(p.observe(4999,true,true,false,true)==A::Wait);
  assert(p.observe(5000,true,true,false,true)==A::Attempt);
  for(unsigned t=5001;t<50000;t+=100)assert(p.observe(t,true,true,false,false)==A::Wait);
  // First reconnect succeeds briefly; 1s link does not replenish budget.
  assert(p.observe(50000,true,true,true,false)==A::Wait);
  assert(p.observe(51000,true,true,false,true)==A::Wait);
  assert(p.observe(65999,true,true,false,true)==A::Wait);
  assert(p.observe(66000,true,true,false,true)==A::Attempt);
  assert(p.observe(111000,true,true,false,true)==A::Stop);
  assert(p.attempts()==2);
  p.reset();assert(p.observe(0,true,true,true,false)==A::Wait);
  p.observe(100,true,true,false,true);
  assert(p.observe(3100,true,true,false,true)==A::Attempt);
  p.observe(3200,true,true,true,false);
  p.observe(63200,true,true,true,false);assert(p.attempts()==0);
  // Untrusted after successful link, explicit stop, wraparound.
  assert(p.observe(63300,true,false,false,true)==A::Stop);
  assert(p.observe(63400,false,true,false,true)==A::Stop);
  assert(p.observe(63500,true,true,false,true)==A::Stop);
  p.observe(0xfffff000,true,true,true,false);p.observe(0xffffff00,true,true,false,true);
  assert(p.observe(10,true,true,false,true)==A::Wait);
  assert(p.observe(2744,true,true,false,true)==A::Attempt);
  // The one-slot render queue may omit a Down snapshot: test that stale
  // Ready frames from a previous transport lifetime cannot be accepted.
  lab::BleLinkEpoch link;
  const auto initial=link.current();
  link.observe(false);assert(link.fresh(initial));
  link.observe(true);const auto ready1=link.current();assert(!link.fresh(initial));
  link.observe(true);assert(link.fresh(ready1));
  link.observe(false);const auto down=link.current();
  assert(!link.fresh(ready1)&&link.fresh(down));
  link.observe(true);const auto ready2=link.current();
  assert(!link.fresh(ready1)&&!link.fresh(down)&&link.fresh(ready2));
  link.invalidate();assert(!link.fresh(ready2));
  // Repeated drain/busy intervals must not age the reconnect timer.
  p.reset();p.observe(0,true,true,true,false);
  assert(p.observe(100,true,true,false,true)==A::Wait);
  assert(p.observe(3000,true,true,false,false)==A::Wait);
  assert(p.observe(20000,true,true,false,true)==A::Wait);
  assert(p.observe(22999,true,true,false,true)==A::Wait);
  assert(p.observe(23000,true,true,false,true)==A::Attempt);
  assert(p.observe(23001,true,true,false,false)==A::Wait);
  assert(p.observe(24000,true,true,false,true)==A::Wait);
  assert(p.observe(39000,true,true,false,true)==A::Attempt);
  assert(p.observe(39001,true,true,false,true)==A::Stop);
  assert(p.reason()==BleReconnect::Reason::Exhausted);
  // Trust loss invalidates the exact previous bond permanently for this
  // host lifetime, even while the controller still has draining work.
  p.reset();p.observe(0,true,true,true,false);
  assert(p.observe(100,true,false,false,false)==A::Wait);
  assert(p.observe(200,true,true,false,true)==A::Stop);
  assert(p.reason()==BleReconnect::Reason::TrustLost);
  assert(p.observe(50000,true,true,false,true)==A::Stop&&p.attempts()==0);
  p.reset();assert(p.observe(0,true,true,false,true)==A::Stop);
  assert(p.reason()==BleReconnect::Reason::NeverReady);
  assert(p.observe(1,false,true,false,true)==A::Stop);
  assert(p.reason()==BleReconnect::Reason::Manual);
  // Exact app classification, no guessing from category, no access to unknown payload.
  wb::Ancs box;wb::Request r{};assert(box.startSession(true));box.setPreview(true);
  auto source=[&](uint8_t event,uint8_t uid){uint8_t b[]={event,0,4,1,uid,0,0,0};return box.notificationSource(b,sizeof b,0);};
  auto id=[&](uint8_t uid,const char* app){
    uint8_t b[128]={0,uid,0,0,0,0,uint8_t(std::strlen(app)),0};
    std::memcpy(b+8,app,std::strlen(app));return box.dataSource(b,8+std::strlen(app),1000);
  };
  assert(source(0,1)==wb::Result::Accepted&&box.busy());
  assert(box.nextRequest(1000,r)&&r.size==6);id(1,"com.tencent.xin.fake");
  assert(!box.busy()&&box.count()==0);
  for(int i=0;i<500;i++){ assert(source(1,1)==wb::Result::NoChange&&!box.nextRequest(1000,r)); }
  source(2,1);assert(source(0,1)==wb::Result::Accepted);assert(box.nextRequest(1000,r)&&r.size==6);
  id(1,"com.tencent.xin");assert(box.count()==1&&box.nextRequest(1000,r)&&r.size==11);
  box.endSession();assert(!box.busy()&&box.count()==0);
  assert(box.startSession(true));assert(source(1,1)==wb::Result::Accepted&&box.nextRequest(1000,r)&&r.size==6);
  // Payload capacity and target-independent static budgets. Old 96-byte
  // ANCS struct budget was 2KiB; 8x128 extra bytes +96 response are intentional.
  // With PR11 Shortcuts the ordinary expanded ANCS object includes the
  // bounded weather/calendar/location packet. Keep the tighter legacy limit
  // for the standalone privacy overlay, and match test_shortcut_sync's
  // existing 4096-byte limit for the combined build.
#if defined(WATCHY_SHORTCUT_SYNC) && WATCHY_SHORTCUT_SYNC
  static_assert(sizeof(wb::Ancs)<=4096,"combined ANCS/shortcut fixed object budget");
#else
  static_assert(sizeof(wb::Ancs)<=2700,"expanded ANCS fixed object budget");
#endif
  static_assert(sizeof(wb::Note)<=248,"eight note record budget");
  static_assert(sizeof(wb::TaskInbox)<256,"original task inbox budget");
  static_assert(sizeof(BleReconnect)<=16,"reconnect scheduler budget");
  std::cout<<"PASS bounded reconnect, wrap, stable reset, trust loss and 500 rejected Modified; ANCS "<<sizeof(wb::Ancs)<<", Note "<<sizeof(wb::Note)<<", TaskInbox "<<sizeof(wb::TaskInbox)<<", Reconnect "<<sizeof(BleReconnect)<<" bytes\n";
}
