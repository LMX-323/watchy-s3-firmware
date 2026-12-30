#include "../Zhiyu/settings_list.hpp"
#include "../Zhiyu/sleep_runtime.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
using I=SettingsIntent;using P=SettingsPage;using R=SettingsConfirmQueue::Result;
int main(){
 SettingsList l;SettingsData d;SettingsConfirmQueue q;
 d.caps.bluetooth=d.caps.wifi=d.caps.battery=true;
 // Rapid down -> confirm: queue an exact display-row intent, then ACK, execute once.
 assert(l.press(8,d)==I::None);
 assert(!settingsKeyAllowed(1,true,true,3,2));
 assert(q.request(l,d,false,100)==R::Deferred);
 assert(q.request(l,d,false,110)==R::Ignore); // repeated/held events cannot create a second intent
 assert(!q.consume(l,d,false,200)&&q.pending());
 assert(q.consume(l,d,true,600)&&!q.pending());
 assert(l.press(1,d)==I::None&&l.page()==P::Display);
 assert(!q.consume(l,d,true,601));
 // Ordinary option changes execute once, mode guard is in the panel/action.
 assert(q.request(l,d,false,700)==R::Deferred);
 assert(q.consume(l,d,true,1200));
 assert(l.press(1,d)==I::FaceToggle);
 assert(!q.consume(l,d,true,1201));
 // Stable physical confirm dispatches immediately without entering the queue.
 assert(q.request(l,d,true,1300)==R::Execute&&!q.pending());
 assert(l.press(1,d)==I::FaceToggle);
 // Changing logical focus, even back to original focus, invalidates queued revision.
 assert(q.request(l,d,false,1400)==R::Deferred);
 l.press(8,d);l.press(4,d);assert(!q.consume(l,d,true,1450)&&!q.pending());
 // Changed current option state must not silently invert a value the user didn't see.
 assert(q.request(l,d,false,1500)==R::Deferred);
 d.pref.round=!d.pref.round;assert(!q.consume(l,d,true,1550));
 // Menu Back/fault/cancel by caller; a different page cannot consume.
 assert(q.request(l,d,false,1600)==R::Deferred);
 l.press(2,d);assert(!q.consume(l,d,true,1650));
 assert(q.request(l,d,false,1700)==R::Deferred);
 q.cancel();assert(!q.consume(l,d,true,1750));
 // Timeout including uint32 wrap.
 assert(q.request(l,d,false,0xfffffff0u)==R::Deferred);
 assert(!q.consume(l,d,true,uint32_t(0xfffffff0u+SettingsConfirmQueue::timeoutMs)));
 // Read-only rows cannot be queued; entering a radio subpage is ordinary.
 l.reset();assert(q.request(l,d,false,2000)==R::Deferred);
 assert(q.consume(l,d,true,2400));l.press(1,d);assert(l.page()==P::Computer);
 assert(q.request(l,d,false,2500)==R::Ignore);
 l.reset();l.press(8,d);l.press(8,d);assert(q.request(l,d,false,2600)==R::Deferred);
 assert(q.consume(l,d,true,2750));l.press(1,d);assert(l.page()==P::Bluetooth);
 // BLE radio, preview, forget and pairing decisions must never defer.
 for(unsigned i=0;i<3;++i){assert(q.request(l,d,false,2800+i)==R::Ignore);l.press(8,d);}
 assert(q.request(l,d,true,2850)==R::Execute&&l.press(1,d)==I::BleForget);
 d.bleChallenge=true;l.press(4,d);assert(q.request(l,d,false,2900)==R::Ignore);
 assert(q.request(l,d,true,2950)==R::Execute&&l.press(1,d)==I::BleConfirm);
 l.press(8,d);assert(q.request(l,d,false,3000)==R::Ignore);
 assert(q.request(l,d,true,3050)==R::Execute&&l.press(1,d)==I::BleCancel);
 d.bleChallenge=false;l.press(2,d);l.press(8,d);l.press(1,d);assert(l.page()==P::Wifi);
 assert(q.request(l,d,false,3100)==R::Ignore);
 // Use actual debounce logic: several fast UP/DOWN events while the panel
 // is busy are applied to logical navigation, with only final focus selected.
 l.reset();lab::sleepdetail::KeyDebounce k;k.begin(0,0,0);assert(!k.update(0,40));
 auto key=[&](uint8_t raw,uint32_t t){
  const auto e=k.update(raw,t);
  if(e==1){const auto qresult=q.request(l,d,false,t);assert(qresult==R::Deferred||qresult==R::Ignore);}
  else if(e){q.cancel();l.press(e,d);}
 };
 key(8,50);key(8,90);key(0,100);key(0,140); // Down display
 key(8,150);key(8,190);key(0,200);key(0,240); // Down Bluetooth
 key(4,250);key(4,290);key(0,300);key(0,340); // Up display again
 assert(l.focus(settingsRows(l.page(),d))==1);
 key(1,350);key(1,390);key(1,550); // confirm, then held, no repeat
 key(1,600);key(1,1200);
 assert(q.pending()&&q.consume(l,d,true,1300));assert(l.press(1,d)==I::None&&l.page()==P::Display);
 key(1,1500);assert(!q.pending());
 key(0,1520);key(0,1560);
 assert(!q.consume(l,d,true,1600));
 puts("PASS actual debounce and coalesced logical focus during BUSY, held confirm dispatch once.");
 puts("PASS one-shot Settings confirm: move-then-ACK, open/toggle, immediate stable, repetition, focus/option/page/chord cancellation, timeout, BLE/WiFi security.");
}
