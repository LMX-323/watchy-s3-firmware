#include "../Zhiyu/sleep_runtime.hpp"
#include <assert.h>
#include <stdio.h>
#include <string.h>

using namespace lab::sleepdetail;

static void test_keys() {
  KeyDebounce k;
  k.begin(0,0,0);
  assert(!k.update(0,39));
  assert(!k.update(0,40));
  assert(!k.releasedFor(119,80));
  assert(k.releasedFor(120,80));

  // Normal button debounce, bounce, hold, release. GPIO45 is dispatch bit 8 awake.
  assert(!k.update(8,130));
  assert(!k.update(0,140));
  assert(!k.update(8,149));
  assert(!k.update(8,188));
  assert(k.update(8,189)==8);
  assert(!k.update(8,1000));
  assert(!k.releasedFor(1000,0));
  assert(!k.update(0,1010));
  assert(!k.update(0,1050));
  assert(k.releasedFor(1130,80));
  assert(!k.update(1,1140));
  assert(k.update(1,1180)==1);
  assert(!k.update(3,1190)); // key held then chord, no second dispatch
  assert(!k.update(3,1230));
  assert(!k.update(2,1240));
  assert(!k.update(2,1280)); // chord to single does not arm
  assert(!k.update(0,1290));
  assert(!k.update(0,1330));
  assert(k.releasedFor(1410,80));

  // Complete chord from released state is intentionally ignored.
  assert(!k.update(3,1500));
  assert(!k.update(3,1540));
  assert(!k.update(1,1600));
  assert(!k.update(1,1640));

  // Valid latched wake tap is dispatched even if released before startup.
  k.begin(0,wakeKeys(1ULL<<7),0);
  assert(!k.update(0,39));
  assert(k.update(0,40)==1);
  assert(!k.update(0,100));
  assert(k.releasedFor(120,80));

  // Held wake key fires once, held key surrounding bounce won't repeat until
  // stable release; next new key works.
  k.begin(4,wakeKeys(1ULL<<0),100);
  assert(k.update(4,140)==4);
  assert(!k.update(4,1000));
  assert(!k.releasedFor(1000,0));
  assert(!k.update(0,1010));
  assert(!k.update(4,1030)); // bounced release
  assert(!k.update(4,1070));
  assert(!k.update(0,1080));
  assert(!k.update(0,1120));
  assert(!k.update(2,1130));
  assert(k.update(2,1170)==2);

  // Ambiguous wake latch / incompatible physical chord: do not dispatch.
  k.begin(3,wakeKeys((1ULL<<7)|(1ULL<<6)),100);
  assert(!k.update(3,140));
  assert(!k.update(1,150));
  assert(!k.update(1,190));
  k.begin(3,1,100);
  assert(!k.update(3,140));
  k.begin(1,0,100); // unproven/cold boot: no synthesized held press
  assert(!k.update(1,140));

  // millis wrap.
  k.begin(0,0,UINT32_MAX-19);
  assert(!k.update(0,19));
  assert(!k.releasedFor(19,0));
  assert(!k.update(0,20));
  assert(k.releasedFor(100,80));
  assert(!k.update(2,101));
  assert(k.update(2,141)==2);

  assert(wakeKeys(0)==0);
  assert(wakeKeys(1ULL<<0)==4);
  assert(wakeKeys(1ULL<<6)==2);
  assert(wakeKeys(1ULL<<7)==1);
  assert(wakeKeys(kRtcMask)==7);
  assert(wakeKeys(1ULL<<45)==0);
  assert(wakeKeys(kRtcMask|(1ULL<<45))==0);
  puts("PASS one-shot wake, released-before-setup, held key, bounce, chords, millis wrap, down awake-only");
}

static void test_rtc() {
  const uint64_t t=1798569599ULL*kSecond+123456u; // arbitrary modern near-minute boundary
  const uint64_t target=nextMinute(t);
  assert(target>t && target-t<=kMinute && target%kMinute==0);
  Retained r=record(1,t,target,t/kSecond-100);
  assert(validRecord(r));
  assert(restore(r,Wake::Timer,target+1000000u,0));
  assert(restore(r,Wake::Keys,t+100000u,1ULL<<7));
  assert(restore(r,Wake::Keys,t+100000u,(1ULL<<7)|(1ULL<<6)));
  assert(!restore(r,Wake::Cold,target+100u,0)); // RTC contents alone insufficient
  assert(!restore(r,Wake::Other,target+100u,0));
  assert(!restore(r,Wake::Keys,target+100u,1ULL<<45));
  assert(!restore(r,Wake::Keys,target+100u,0));
  assert(!restore(r,Wake::Timer,t-1,0));
  assert(!restore(r,Wake::Timer,target+10*kSecond+1,0));
  assert(!restore(r,Wake::Timer,0,0));
  Retained f=r; f.startUs^=1; assert(!validRecord(f));
  f=r; f.crc^=1; assert(!validRecord(f));
  f=r; f.magic=0; assert(!validRecord(f));
  f=r; f.version++; assert(!validRecord(f));
  f=r; f.reserved=1; assert(!validRecord(f));
  assert(!validRecord(record(0,t,target,t/kSecond)));
  assert(!validRecord(record(1,t,target+1,t/kSecond)));
  assert(!validRecord(record(1,t,target,t/kSecond+1)));

  // A real timer wake too early cannot be accepted, even with valid retained CRC.
  const uint64_t longStart=target+1234;
  Retained longer=record(2,longStart,nextMinute(longStart),t/kSecond);
  assert(!restore(longer,Wake::Timer,longStart+2*kSecond,0));
  assert(restore(longer,Wake::Timer,longer.targetUs-1*kSecond,0));
  // CRC check standard known vector.
  static const char s[]="123456789";
  assert(crc32(reinterpret_cast<const uint8_t*>(s),strlen(s))==0xcbf43926u);

  // Explicit UTC midnight and leap-day transitions require no local-zone arithmetic.
  const uint64_t eve=1735775999ULL*kSecond+500000u; // UTC 2025-01-01 23:59:59.5
  assert(nextMinute(eve)==1735776000ULL*kSecond);
  assert((nextMinute(eve)/kSecond)%86400==0);
  const uint64_t leap=1835481599ULL*kSecond+123456u; // 2028-02-29 23:59:59.123456 UTC
  assert(nextMinute(leap)==1835481600ULL*kSecond);
  assert(nextMinute((kMaxEpoch-1)*kSecond)==0);
  assert(!validUs(0));
  assert(!validEpoch(kMinEpoch-1));
  assert(!validEpoch(kMaxEpoch));
  puts("PASS CRC, deep-only retention, timer/EXT1 plausibility, cold reset and midnight, range");
}

static void test_sleep_gate() {
  Gate g{};
  g.enabled=g.trusted=g.panelReady=g.uiIdle=g.keysReleased=g.usbClear=g.graceDone=true;
  g.nowUs=1798548000ULL*kSecond+12*kSecond+123456u;
  g.renderedEpoch=g.nowUs/kSecond;
  assert(sleepTarget(g)==(1798548060ULL)*kSecond);
  Gate bad=g; bad.enabled=false; assert(!sleepTarget(bad));
  bad=g; bad.trusted=false; assert(!sleepTarget(bad));
  bad=g; bad.panelReady=false; assert(!sleepTarget(bad));
  bad=g; bad.uiIdle=false; assert(!sleepTarget(bad));
  bad=g; bad.keysReleased=false; assert(!sleepTarget(bad));
  bad=g; bad.usbClear=false; assert(!sleepTarget(bad));
  bad=g; bad.graceDone=false; assert(!sleepTarget(bad));
  bad=g; bad.nowUs=0; assert(!sleepTarget(bad));
  bad=g; bad.renderedEpoch=0; assert(!sleepTarget(bad));
  bad=g; bad.renderedEpoch-=60; assert(!sleepTarget(bad));
  bad=g; bad.renderedEpoch+=60; assert(!sleepTarget(bad));
  bad=g; bad.nowUs=nextMinute(g.nowUs)-249999u; assert(!sleepTarget(bad));
  bad.nowUs=nextMinute(g.nowUs)-250000u; assert(sleepTarget(bad));
  puts("PASS sleep gating on USB, keys, valid time, confirmed current-minute frame, idle, grace and minimum interval");
}
int main() {
  test_keys(); test_rtc(); test_sleep_gate();
  puts("PASS sleep policy tests");
}
