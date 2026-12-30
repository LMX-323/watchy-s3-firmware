#include "../Zhiyu/privacy_frame.hpp"
#include <cassert>
#include <cstdio>
struct Note{uint32_t uid;char text[4];};
using namespace lab;
int main(){
  PrivateFrameGuard g;Note notes[2]={{7,"one"},{8,"two"}};
  assert(!g.requestErase(false,false,notes,0,0)); // no exposed body
  PrivateFrame f;f.note=true;f.uid=7;g.submit(f);g.acknowledge();
  assert(!g.requestErase(true,true,notes,2,0)); // ordinary metadata/count increase
  notes[1].text[0]=0;assert(!g.requestErase(true,true,notes,2,0)); // other body removed
  notes[0].text[0]=0;assert(g.requestErase(true,true,notes,2,0)); // displayed body removed
  assert(!g.requestErase(false,false,notes,0,0)); // one pending erase
  g.submit(PrivateFrame{});g.acknowledge();assert(!g.requestErase(false,false,notes,0,0));
  notes[0].text[0]='x';g.submit(f); // in flight
  assert(g.requestErase(false,true,notes,2,0)); // opt-out before ACK
  g.acknowledge();assert(!g.requestErase(false,true,notes,2,0)); // old frame ACK doesn't clear latch
  g.submit(PrivateFrame{});g.acknowledge();assert(!g.requestErase(false,true,notes,2,0));
  PrivateFrame key;key.passkey=11;g.submit(key);g.acknowledge();
  assert(!g.requestErase(false,false,notes,0,11)); // still current
  assert(g.requestErase(false,false,notes,0,0)); // passkey disappeared
  g.submit({});g.acknowledge();assert(!g.requestErase(false,false,notes,0,0));
  // Even if challenge remains current for this tick, leaving its Settings
  // subpage must full-erase the target instead of showing a partial ghost.
  g.submit(key);g.acknowledge();
  assert(!g.requestPasskeyDeparture(true));
  assert(g.requestPasskeyDeparture(false)&&g.erasePending());
  assert(!g.requestPasskeyDeparture(false)&&!g.requestErase(false,false,notes,0,11));
  g.submit({});g.acknowledge();
  assert(!g.requestPasskeyDeparture(false)&&!g.erasePending());
  // A passkey still in-flight may be exposed before the queued target.
  g.submit(key);assert(g.requestPasskeyDeparture(false));
  g.acknowledge();assert(!g.requestPasskeyDeparture(false));
  g.submit({});g.acknowledge();assert(!g.requestPasskeyDeparture(false));
  puts("PASS private-frame erase: visible/in-flight only, one latch, ordinary status unchanged, ACK and passkey");
}
