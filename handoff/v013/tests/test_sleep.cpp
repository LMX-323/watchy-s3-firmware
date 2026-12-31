#include "../Zhiyu/sleep_runtime.hpp"
#include <assert.h>
#include <stdio.h>
#include <string.h>

using namespace lab::sleepdetail;

static void test_keys() {
  KeyDebounce k;
  k.begin(0,0,0);
  assert(!k.update(0,39)); assert(!k.update(0,40));
  assert(!k.releasedFor(119,80)); assert(k.releasedFor(120,80));
  // DOWN and UP still dispatch after 40ms, once and only awake for DOWN.
  assert(!k.update(8,130)); assert(!k.update(0,140)); assert(!k.update(8,149));
  assert(!k.update(8,188)); assert(k.update(8,189)==8);
  assert(!k.update(8,1000)); assert(!k.releasedFor(1000,0));
  assert(!k.update(0,1010)); assert(!k.update(0,1050)); assert(k.releasedFor(1130,80));
  // MENU receives 160ms additional arbitration; staggered BACK wins.
  assert(!k.update(1,1140)); assert(!k.update(1,1180)); assert(!k.update(1,1250));
  assert(!k.update(3,1260)); assert(!k.update(3,1300)); assert(!k.update(3,2600));
  assert(!k.update(2,2610)); assert(!k.update(2,2650)); assert(!k.update(0,2660)); assert(!k.update(0,2700));
  assert(k.releasedFor(2780,80));
  // Ordinary single MENU tap survives release before arbitration finishes.
  assert(!k.update(1,2800)); assert(!k.update(1,2840)); assert(!k.update(0,2850));
  assert(k.update(0,2890)==1); assert(k.releasedFor(2970,80)); assert(!k.update(0,2999)); assert(!k.update(0,3000));
  assert(!k.update(0,3010));
  // Complete chord is ignored until all keys release.
  assert(!k.update(3,3100)); assert(!k.update(3,3140));
  assert(!k.update(1,3200)); assert(!k.update(1,3240)); assert(!k.update(1,3500));
  // Valid latched MENU tap released before setup still fires once.
  k.begin(0,wakeKeys(1ULL<<7),0);
  assert(!k.update(0,39)); assert(!k.update(0,40)); assert(!k.update(0,199)); assert(k.update(0,200)==1);
  assert(!k.update(0,201)); assert(k.releasedFor(280,80));
  // Latched MENU plus staggered BACK suppresses single wake dispatch.
  k.begin(1,wakeKeys(1ULL<<7),100);
  assert(!k.update(1,140)); assert(!k.update(3,210)); assert(!k.update(3,250)); assert(!k.update(3,1000));
  k.begin(4,wakeKeys(1ULL<<0),100);
  assert(k.update(4,140)==4); assert(!k.update(4,1000)); assert(!k.releasedFor(1000,0));
  assert(!k.update(0,1010)); assert(!k.update(4,1030)); assert(!k.update(4,1070));
  assert(!k.update(0,1080)); assert(!k.update(0,1120)); assert(!k.update(2,1130));
  assert(!k.update(2,1170)); assert(k.update(2,1330)==2); assert(!k.update(2,1400));
  // Ambiguous wake latch / incompatible physical chord / cold held key.
  k.begin(3,wakeKeys((1ULL<<7)|(1ULL<<6)),100);
  assert(!k.update(3,140)); assert(!k.update(1,150)); assert(!k.update(1,190)); assert(!k.update(1,400));
  k.begin(3,1,100); assert(!k.update(3,140)); assert(!k.update(3,500));
  k.begin(1,0,100); assert(!k.update(1,140)); assert(!k.update(1,500));
  k.begin(0,0,UINT32_MAX-19); assert(!k.update(0,19)); assert(!k.releasedFor(19,0));
  assert(!k.update(0,20)); assert(k.releasedFor(100,80));
  assert(!k.update(2,101)); assert(!k.update(2,141)); assert(k.update(2,301)==2);
  // A rapid, independently debounced release lets the next directional
  // press through instead of canceling the previous Menu candidate.
  k.begin(0,0,0); assert(!k.update(0,40));
  assert(!k.update(1,50)); assert(!k.update(1,90)); assert(!k.update(0,100));
  assert(!k.update(0,139)); assert(k.update(0,140)==1);
  assert(!k.update(4,150)); assert(k.update(4,190)==4);
  assert(!k.update(0,200)); assert(!k.update(0,240));
  assert(!k.update(2,250)); assert(!k.update(2,290)); assert(!k.update(0,300));
  assert(k.update(0,340)==2);
  // A second key before stable release remains ambiguous and suppresses both.
  k.begin(0,0,0); assert(!k.update(0,40)); assert(!k.update(1,50)); assert(!k.update(1,90));
  assert(!k.update(0,100)); assert(!k.update(2,120)); assert(!k.update(2,160));
  assert(!k.update(2,350)); assert(!k.update(0,360)); assert(!k.update(0,400));
  // Raw overlap still suppresses a chord even on the final 40 ms release edge.
  k.begin(0,0,0); assert(!k.update(0,40)); assert(!k.update(1,50)); assert(!k.update(1,90));
  assert(!k.update(0,100)); assert(!k.update(3,139)); assert(!k.update(3,179));
  assert(!k.update(3,1500)); assert(!k.update(0,1510)); assert(!k.update(0,1550));
  assert(wakeKeys(0)==0); assert(wakeKeys(1ULL<<0)==4); assert(wakeKeys(1ULL<<6)==2);
  assert(wakeKeys(1ULL<<7)==1); assert(wakeKeys(kRtcMask)==7); assert(wakeKeys(1ULL<<45)==0);
  assert(wakeKeys(kRtcMask|(1ULL<<45))==0);
  puts("PASS one-shot wake, held/bounced, staggered chord arbitration, short taps, millis wrap, down awake-only");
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

static void test_warm() {
  const uint64_t t=1798548000ULL*kSecond+500000u;
  const uint32_t on=kPrefKnown|kPrefOn|kClockValid;
  const uint32_t off=kPrefKnown|kClockValid;
  Continuity r=continuity(on,5,t,t/kSecond-100);
  assert(validContinuity(r));
  assert(restorePreference(r,ResetKind::Warm) && restoreClock(r,ResetKind::Warm,t+10*kSecond));
  assert(restorePreference(r,ResetKind::Deep) && restoreClock(r,ResetKind::Deep,t+10*kSecond));
  assert(!restorePreference(r,ResetKind::Cold) && !restoreClock(r,ResetKind::Cold,t+10*kSecond));
  assert(!restorePreference(r,ResetKind::Unsafe) && !restoreClock(r,ResetKind::Unsafe,t+10*kSecond));
  assert(!restoreClock(r,ResetKind::Warm,t-1));
  assert(!restoreClock(r,ResetKind::Warm,0));
  r=continuity(off,5,t,t/kSecond-100);
  assert(restorePreference(r,ResetKind::Warm) && !(r.flags&kPrefOn));
  assert(restoreClock(r,ResetKind::Warm,t+1));
  // Clock can be invalid yet an explicit preference remains known after warm reset.
  r=continuity(kPrefKnown|kPrefOn,0,0,0);
  assert(restorePreference(r,ResetKind::Warm) && !restoreClock(r,ResetKind::Warm,t));
  // A host T can replace the unknown record, but cannot turn unknown preference ON.
  r=continuity(kClockValid,0,t,t/kSecond);
  assert(!restorePreference(r,ResetKind::Warm) && restoreClock(r,ResetKind::Warm,t));
  r=continuity(on|kSafetyLock,5,t,t/kSecond-100);
  assert(validContinuity(r) && (r.flags&kSafetyLock));
  r.crc^=1; assert(!restorePreference(r,ResetKind::Warm) && !restoreClock(r,ResetKind::Warm,t));
  assert(!validContinuity(continuity(kPrefOn,0,0,0)));
  assert(!validContinuity(continuity(kClockValid,0,t,t/kSecond+1)));
  assert(!validContinuity(continuity(kPrefKnown,0,t,t/kSecond)));
  puts("PASS warm/deep continuity, power/brownout fail closed, rollback, explicit OFF, invalid time and host recovery, safety lock");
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
  test_keys(); test_rtc(); test_warm(); test_sleep_gate();
  puts("PASS sleep policy tests");
}
