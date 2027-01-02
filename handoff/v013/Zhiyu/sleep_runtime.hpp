#pragma once
// Watchy-S3 v0.13 real-device sleep runtime. The portable policy is host-testable.
// Only verified key inputs and RTC/timer sleep are configured. No NVS, PSRAM, radio,
// peripheral rail, charging, SD, or external crystal controls are touched.
#include <stdint.h>
#include <stddef.h>
#include <limits.h>

namespace lab {
namespace sleepdetail {

constexpr uint64_t kMinEpoch = 1735689600ULL; // UTC 2025-01-01
constexpr uint64_t kMaxEpoch = 4102444800ULL; // UTC 2100-01-01 (exclusive)
constexpr uint64_t kSecond = 1000000ULL;
constexpr uint64_t kMinute = 60ULL * kSecond;
constexpr uint64_t kRtcMask = (1ULL << 7) | (1ULL << 6) | (1ULL << 0);
constexpr uint32_t kDebounce = 40;
constexpr uint32_t kTimerWindow = 3000;   // allow native CDC enumeration; renderer may take longer
constexpr uint32_t kKeyWindow = 20000;    // maintenance access after a key wake
constexpr uint32_t kUsbGuard = 20000;     // host detect may briefly disappear
constexpr uint32_t kMagic = 0x57593132u; // WY12
constexpr uint32_t kVersion = 2;
constexpr uint64_t kQuarter = 15ULL*kMinute;
constexpr uint64_t kPpgPrewakeLead = 20ULL*kSecond;

inline bool validEpoch(uint64_t epoch) { return epoch >= kMinEpoch && epoch < kMaxEpoch; }
inline bool validUs(uint64_t us) { return validEpoch(us / kSecond); }
inline bool oneBit(uint8_t mask) { return mask != 0 && (mask & (mask - 1u)) == 0; }
inline uint32_t elapsed(uint32_t now, uint32_t since) { return now - since; } // millis wrap-safe
// Only USB-host detect / RX evidence, never a physical-cable or charging detector.
// The same recent-evidence window serves sleep and battery; cold/warm battery
// sampling also waits through the *existing* startup maintenance interval.
class UsbGuard {
  bool seen_=false,bootReady_=false;
  uint32_t last_=0,boot_=0;
 public:
  void begin(uint32_t now,bool verifiedDeep){seen_=false;bootReady_=verifiedDeep;last_=boot_=now;}
  void observe(uint32_t now,bool present){if(present){seen_=true;last_=now;}}
  bool clear(uint32_t now,bool present)const{return !present&&(!seen_||elapsed(now,last_)>=kUsbGuard);}
  bool batteryClear(uint32_t now,bool present){observe(now,present);if(!bootReady_&&elapsed(now,boot_)>=kKeyWindow)bootReady_=true;return clear(now,present)&&bootReady_;}
};
inline uint8_t wakeKeys(uint64_t rtcMask) {
  // GPIO45 is awake-only; a source outside the configured mask is not a valid wake event.
  if (rtcMask & ~kRtcMask) return 0;
  return uint8_t(((rtcMask >> 7) & 1u) | (((rtcMask >> 6) & 1u) << 1) |
                 ((rtcMask & 1u) << 2));
}

enum class Wake : uint8_t { Cold, Timer, Keys, Other };

struct Retained {
  uint32_t magic;
  uint32_t version;
  uint32_t seq;
  uint32_t flags; // 1 = user opted into sleep
  uint64_t startUs;
  uint64_t targetUs;  // exact next UTC minute, or authorized quarter prewake
  uint64_t syncEpoch; // last explicit reference (diagnostic only)
  uint32_t crc;
  uint32_t reserved;
};
static_assert(sizeof(Retained) == 48, "RTC retention budget changed");
static_assert(offsetof(Retained, crc) == 40, "RTC retention layout changed");

inline uint32_t crc32(const uint8_t* p, size_t len) {
  uint32_t crc = 0xffffffffu;
  for (size_t i=0; i<len; ++i) {
    crc ^= p[i];
    for (unsigned j=0; j<8; ++j) crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
  }
  return ~crc;
}
inline uint64_t nextMinute(uint64_t nowUs) {
  if (!validUs(nowUs)) return 0;
  const uint64_t next = (nowUs / kMinute + 1) * kMinute;
  return validUs(next) ? next : 0;
}
// An early target is admissible only before a quarter boundary and only
// exactly 20 seconds before that *next* minute; an arbitrary timer request
// cannot change the normal cadence or retention plausibility bounds.
inline bool prewakeTarget(uint64_t nowUs,uint64_t targetUs) {
  const uint64_t minute=nextMinute(nowUs);
  return minute&&minute%kQuarter==0&&targetUs==minute-kPpgPrewakeLead&&targetUs>nowUs;
}
inline bool validTarget(uint64_t nowUs,uint64_t targetUs) {
  return targetUs>nowUs&&(targetUs==nextMinute(nowUs)||prewakeTarget(nowUs,targetUs));
}
inline Retained record(uint32_t seq, uint64_t nowUs, uint64_t targetUs, uint64_t syncEpoch) {
  Retained r{};
  r.magic=kMagic; r.version=kVersion; r.seq=seq; r.flags=1;
  r.startUs=nowUs; r.targetUs=targetUs; r.syncEpoch=syncEpoch;
  r.crc=crc32(reinterpret_cast<const uint8_t*>(&r), offsetof(Retained, crc));
  return r;
}
inline bool validRecord(const Retained& r) {
  return r.magic == kMagic && r.version == kVersion &&
         r.flags == 1 && r.seq != 0 && r.reserved == 0 &&
         validUs(r.startUs) && validTarget(r.startUs,r.targetUs) && validEpoch(r.syncEpoch) &&
         r.syncEpoch <= r.startUs / kSecond &&
         r.crc == crc32(reinterpret_cast<const uint8_t*>(&r), offsetof(Retained, crc));
}
inline bool restore(const Retained& r, Wake wake, uint64_t nowUs, uint64_t rtcMask) {
  if (!validRecord(r) || !validUs(nowUs)) return false;
  if (wake != Wake::Timer && wake != Wake::Keys) return false;
  if (wake == Wake::Keys && !wakeKeys(rtcMask)) return false;
  // RTC+HRT time should be consistent with the programmed interval. Conservative
  // plausibility bounds include boot latency and RC calibration error. This is NOT
  // a drift measurement; both timer and system clock may share a slow clock.
  if (nowUs < r.startUs || nowUs > r.targetUs + 10 * kSecond) return false;
  if (wake == Wake::Timer && nowUs + 2 * kSecond < r.targetUs) return false;
  return true;
}

// Independent warm-reset journal. Never restores the saved clock value: a CRC
// and reset reason alone do not demonstrate clock continuity. A running SDK
// RTC/HRT wall clock must be plausible and >= the last observed checkpoint.
enum class ResetKind : uint8_t { Cold, Warm, Deep, Unsafe };
constexpr uint32_t kContinuityMagic=0x57593133u;
constexpr uint32_t kPrefKnown=1u, kPrefOn=2u, kClockValid=4u, kSafetyLock=8u;
struct Continuity {
  uint32_t magic, version, flags, seq;
  uint64_t checkpointUs, syncEpoch;
  uint32_t crc, reserved;
};
static_assert(sizeof(Continuity)==40,"RTC journal layout");
inline Continuity continuity(uint32_t flags,uint32_t seq,uint64_t us,uint64_t sync) {
  Continuity r{kContinuityMagic,1,flags,seq,us,sync,0,0};
  r.crc=crc32(reinterpret_cast<const uint8_t*>(&r),offsetof(Continuity,crc));
  return r;
}
inline bool validContinuity(const Continuity& r) {
  if (r.magic!=kContinuityMagic || r.version!=1 || r.reserved ||
      (r.flags&~15u) || ((r.flags&kPrefOn) && !(r.flags&kPrefKnown)) ||
      r.crc!=crc32(reinterpret_cast<const uint8_t*>(&r),offsetof(Continuity,crc))) return false;
  if (r.flags&kClockValid)
    return validUs(r.checkpointUs) && validEpoch(r.syncEpoch) && r.syncEpoch<=r.checkpointUs/kSecond;
  return r.checkpointUs==0 && r.syncEpoch==0;
}
inline bool restorePreference(const Continuity& r,ResetKind kind) {
  return (kind==ResetKind::Warm || kind==ResetKind::Deep) && validContinuity(r) && (r.flags&kPrefKnown);
}
inline bool restoreClock(const Continuity& r,ResetKind kind,uint64_t nowUs) {
  return (kind==ResetKind::Warm || kind==ResetKind::Deep) && validContinuity(r) &&
    (r.flags&kClockValid) && validUs(nowUs) && nowUs>=r.checkpointUs;
}

// Delay MENU/BACK single presses for a 160 ms chord window. Other keys
// remain at 40 ms debounce. A chord begun within the arbitration window
// suppresses both single events. A much later second key cannot undo a
// navigation already dispatched; maintenance still wins on a 1.2s hold.
constexpr uint32_t kChordWindow=160;
class KeyDebounce {
  uint8_t raw_=0, stable_=0, pending_=0, candidate_=0;
  uint32_t changed_=0, releasedSince_=0, candidateSince_=0;
  bool known_=false, armed_=false, candidateFromWake_=false;
public:
  void begin(uint8_t raw, uint8_t latchedWake, uint32_t now) {
    raw_=raw&15u; stable_=0; changed_=releasedSince_=candidateSince_=now;
    known_=false; armed_=false; candidate_=0; candidateFromWake_=false;
    pending_=oneBit(latchedWake) ? latchedWake : 0;
  }
  uint8_t update(uint8_t raw,uint32_t now) {
    raw&=15u;
    if (raw!=raw_) { raw_=raw; changed_=now; }
    // Chord intent wins immediately even while debouncing the second key.
    if ((raw_&3u)==3u || (candidate_ && (raw_&~candidate_))) {
      pending_=candidate_=0; armed_=false; candidateFromWake_=false;
    }
    if (elapsed(now,changed_)>=kDebounce && (!known_||raw_!=stable_)) {
      known_=true; stable_=raw_;
      if (pending_) {
        const uint8_t event=(stable_==0||stable_==pending_) ? pending_ : 0;
        pending_=0; armed_=false;
        if (event&3u) { candidate_=event; candidateSince_=now; candidateFromWake_=true; }
        else if (event) {
          if (!stable_) { armed_=true; releasedSince_=now; }
          return event;
        }
      } else if (!stable_ && !candidate_) { armed_=true; releasedSince_=now; }
      else if (armed_) {
        armed_=false;
        if (oneBit(stable_)) {
          if (stable_&3u) { candidate_=stable_; candidateSince_=now; candidateFromWake_=false; }
          else return stable_;
        }
      }
    }
    // A normal single press can finish early only after its physical RELEASE
    // is independently debounced. It then cannot become a held two-key chord.
    // Wake-latched presses retain the original full 160ms arbitration.
    const bool releasedTap=candidate_&&!candidateFromWake_&&!stable_&&!raw_&&
                           elapsed(now,changed_)>=kDebounce;
    if (candidate_ && (releasedTap||elapsed(now,candidateSince_)>=kChordWindow)) {
      const uint8_t event=candidate_;
      candidate_=0; candidateFromWake_=false;
      if (!raw_ && !stable_) { armed_=true; releasedSince_=now; }
      return event;
    }
    return 0;
  }
  bool releasedFor(uint32_t now,uint32_t ms) const {
    return known_ && armed_ && !stable_ && !raw_ && !pending_ && !candidate_ &&
      elapsed(now,changed_)>=kDebounce && elapsed(now,releasedSince_)>=ms;
  }
};

struct Gate {
  bool enabled=false, trusted=false, panelReady=false, uiIdle=false;
  bool keysReleased=false, usbClear=false, graceDone=false;
  uint64_t nowUs=0, renderedEpoch=0, prewakeEpoch=0;
};
inline uint64_t sleepTarget(const Gate& g) {
  if (!g.enabled || !g.trusted || !g.panelReady || !g.uiIdle ||
      !g.keysReleased || !g.usbClear || !g.graceDone || !validUs(g.nowUs) ||
      !validEpoch(g.renderedEpoch) || g.renderedEpoch / 60 != g.nowUs / kMinute) return 0;
  uint64_t target=nextMinute(g.nowUs);
  // Request is passed only from an enabled/verified PPG schedule after its
  // independent battery/owner gates. On malformed or already elapsed early
  // requests retain the ordinary next minute rather than invent a timer.
  if(validEpoch(g.prewakeEpoch)){
    const uint64_t early=g.prewakeEpoch*kSecond;
    if(prewakeTarget(g.nowUs,early)&&early-g.nowUs>=250000u)target=early;
  }
  // A near-boundary short sleep would cost another boot and could skip a frame.
  return target>g.nowUs && target-g.nowUs>=250000u ? target : 0;
}

} // namespace sleepdetail
} // namespace lab

#ifdef ARDUINO
#include <Arduino.h>
#include <driver/rtc_io.h>
#include <driver/usb_serial_jtag.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <esp_attr.h>
#include <sys/time.h>

namespace lab {
namespace sleepdetail {
RTC_DATA_ATTR static Retained rtcRecord{};
RTC_NOINIT_ATTR static Continuity rtcContinuity;
constexpr int kPins[4]={7,6,0,45};
}

class SleepRuntime {
  using Wake=sleepdetail::Wake;
  sleepdetail::KeyDebounce keys_;
  sleepdetail::Retained previous_{};
  Wake wake_=Wake::Cold;
  esp_reset_reason_t reset_=ESP_RST_UNKNOWN;
  esp_sleep_wakeup_cause_t wakeCause_=ESP_SLEEP_WAKEUP_UNDEFINED;
  uint64_t wakeMask_=0, syncEpoch_=0, lastUs_=0, bootUs_=0;
  int64_t syncCorrection_=0;
  bool correctionKnown_=false, enabled_=false, trusted_=false;
  sleepdetail::UsbGuard usbGuard_;
  bool chord_=false, chordDone_=false, wokeValid_=false;
  bool prefKnown_=false, prefOn_=false, safetyLock_=false;
  uint64_t checkpointUs_=0;
  const char* source_="none";
  const char* blocked_="boot";
  uint32_t lastActivity_=0, grace_=sleepdetail::kKeyWindow, chordSince_=0;
  uint32_t seq_=0, maintenanceSince_=0, maintenanceMs_=0;
  uint8_t rawLast_=0;
  const char* fault_="none";
  static bool getWall(uint64_t& us) {
    timeval tv{};
    if (gettimeofday(&tv,nullptr) || tv.tv_sec < 0 || tv.tv_usec < 0 || tv.tv_usec >= 1000000) return false;
    const uint64_t s=static_cast<uint64_t>(tv.tv_sec);
    if (!sleepdetail::validEpoch(s)) return false;
    us=s*sleepdetail::kSecond+static_cast<uint64_t>(tv.tv_usec);
    return true;
  }
  uint8_t readRaw() const {
    uint8_t mask=0;
    for (unsigned i=0;i<4;++i) if (!digitalRead(sleepdetail::kPins[i])) mask|=uint8_t(1u<<i);
    return mask;
  }
  bool usbHost() const { return usb_serial_jtag_is_connected(); }
  void observeUsb(uint32_t now) {
    usbGuard_.observe(now,usbHost() || Serial.available()>0);
  }
  bool graceDone(uint32_t now) {
    if (maintenanceMs_ && sleepdetail::elapsed(now,maintenanceSince_)>=maintenanceMs_) maintenanceMs_=0;
    return !maintenanceMs_ && sleepdetail::elapsed(now,lastActivity_)>=grace_;
  }
  bool usbClear(uint32_t now) const {
    return usbGuard_.clear(now,usbHost());
  }
  static void restoreDigitalKeys() {
    for (unsigned i=0;i<3;++i) {
      const gpio_num_t p=static_cast<gpio_num_t>(sleepdetail::kPins[i]);
      // RTC EXT1 may leave RTC mux/hold active. Return to the verified input-only baseline.
      rtc_gpio_hold_dis(p);
      rtc_gpio_deinit(p);
    }
    for (unsigned i=0;i<4;++i) pinMode(sleepdetail::kPins[i],INPUT);
  }
  static bool configureRtcKeys() {
    for (unsigned i=0;i<3;++i) {
      const gpio_num_t p=static_cast<gpio_num_t>(sleepdetail::kPins[i]);
      if (!esp_sleep_is_valid_wakeup_gpio(p) ||
          rtc_gpio_init(p)!=ESP_OK ||
          rtc_gpio_set_direction(p,RTC_GPIO_MODE_INPUT_ONLY)!=ESP_OK ||
          rtc_gpio_pulldown_dis(p)!=ESP_OK ||
          rtc_gpio_pullup_en(p)!=ESP_OK) return false;
    }
    return true;
  }
  static bool rtcKeysHigh() {
    for (unsigned i=0;i<3;++i)
      if (!rtc_gpio_get_level(static_cast<gpio_num_t>(sleepdetail::kPins[i]))) return false;
    return digitalRead(sleepdetail::kPins[3])!=LOW; // awake-only key must also be released
  }
  static void clearWakeSources() {
    // IDF may return INVALID_STATE when nothing was enabled. There are no other
    // runtime deep-sleep owners in this candidate.
    (void)esp_sleep_disable_ext1_wakeup_io(0);
    (void)esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  }
  sleepdetail::ResetKind resetKind() const {
    using R=sleepdetail::ResetKind;
    switch(reset_) {
      case ESP_RST_SW: case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return R::Warm;
      case ESP_RST_DEEPSLEEP: return R::Deep;
      case ESP_RST_POWERON: return R::Cold;
      default: return R::Unsafe;
    }
  }
  void checkpoint() {
    using namespace sleepdetail;
    const uint32_t flags=(prefKnown_?kPrefKnown:0)|(prefOn_?kPrefOn:0)|(trusted_?kClockValid:0)|(safetyLock_?kSafetyLock:0);
    const Continuity r=continuity(flags,seq_,trusted_?lastUs_:0,trusted_?syncEpoch_:0);
    // Invalidate first, publish magic last. Interrupted update fails closed.
    rtcContinuity.magic=0;
    __sync_synchronize();
    rtcContinuity.version=r.version; rtcContinuity.flags=r.flags; rtcContinuity.seq=r.seq;
    rtcContinuity.checkpointUs=r.checkpointUs; rtcContinuity.syncEpoch=r.syncEpoch;
    rtcContinuity.crc=r.crc; rtcContinuity.reserved=0;
    __sync_synchronize();
    rtcContinuity.magic=r.magic;
    checkpointUs_=trusted_?lastUs_:0;
  }
  void refreshEnabled() { enabled_=prefKnown_ && prefOn_ && trusted_ && !safetyLock_; }
  void fail(const char* why) {
    sleepdetail::rtcRecord.magic=0;
    clearWakeSources();
    restoreDigitalKeys();
    safetyLock_=true; refreshEnabled(); fault_=why; activity(); checkpoint();
    // Preserve debounce state: a real key that arrived during sleep setup
    // must be observed as a normal press, rather than suppressed after rejection.
  }
  bool getTrustedWall(uint64_t& us) {
    if (!trusted_) return false;
    if (!getWall(us) || (us<lastUs_ && lastUs_-us>=sleepdetail::kSecond)) {
      trusted_=false; source_="none"; refreshEnabled(); fault_="clock-invalid"; sleepdetail::rtcRecord.magic=0; checkpoint();
      return false;
    }
    if (us<lastUs_) us=lastUs_; // small subsecond calibration jitter
    lastUs_=us;
    if (us>=checkpointUs_+5*sleepdetail::kSecond) checkpoint();
    return true;
  }
public:
  void begin() {
    reset_=esp_reset_reason(); wakeCause_=esp_sleep_get_wakeup_cause();
    if (reset_==ESP_RST_DEEPSLEEP) {
      if (wakeCause_==ESP_SLEEP_WAKEUP_TIMER) wake_=Wake::Timer;
      else if (wakeCause_==ESP_SLEEP_WAKEUP_EXT1) { wake_=Wake::Keys; wakeMask_=esp_sleep_get_ext1_wakeup_status(); }
      else wake_=Wake::Other;
    }
    const auto kind=resetKind();
    using namespace sleepdetail;
    const Continuity journal=rtcContinuity;
    previous_=rtcRecord; rtcRecord.magic=0;
    prefKnown_=restorePreference(journal,kind);
    prefOn_=prefKnown_ && (journal.flags&kPrefOn);
    safetyLock_=(kind==ResetKind::Warm || kind==ResetKind::Deep) &&
      validContinuity(journal) && (journal.flags&kSafetyLock);
    uint64_t nowUs=0;
    const bool actual=getWall(nowUs);
    wokeValid_=actual && kind==ResetKind::Deep && restore(previous_,wake_,nowUs,wakeMask_) &&
      restoreClock(journal,kind,nowUs) && journal.seq==previous_.seq;
    trusted_=actual && ((kind==ResetKind::Warm && restoreClock(journal,kind,nowUs))||wokeValid_);
    if (trusted_) {
      lastUs_=bootUs_=nowUs; seq_=journal.seq; syncEpoch_=journal.syncEpoch;
      source_=wokeValid_?"rtc-deep":"rtc-warm";
      fault_=safetyLock_?"retained-safety-lock":"none";
    } else {
      seq_=validContinuity(journal) && (kind==ResetKind::Warm||kind==ResetKind::Deep)?journal.seq:0;
      if (kind==ResetKind::Deep) { fault_="rtc-retention-invalid"; safetyLock_=true; }
      else if (kind==ResetKind::Warm) fault_="warm-needs-sync";
      else fault_="cold-needs-sync";
    }
    refreshEnabled(); checkpoint();
    clearWakeSources(); restoreDigitalKeys();
    const uint32_t now=millis();
    rawLast_=readRaw();
    keys_.begin(rawLast_,wokeValid_ && wake_==Wake::Keys ? sleepdetail::wakeKeys(wakeMask_) : 0,now);
    lastActivity_=now;
    grace_=wokeValid_ && wake_==Wake::Timer ? sleepdetail::kTimerWindow : sleepdetail::kKeyWindow;
    usbGuard_.begin(now,wokeValid_);observeUsb(now);
  }
  bool enabled() const { return enabled_; }
  bool preferenceKnown() const { return prefKnown_; }
  bool preferenceEnabled() const { return prefOn_; }
  const char* timeSource() const { return source_; }
  bool hostPreferenceEligible() const { return resetKind()==sleepdetail::ResetKind::Cold && !prefKnown_; }
  bool usbConnected() const { return usbHost(); }
  bool batteryUsbClear(){const uint32_t now=millis();return usbGuard_.batteryClear(now,usbHost()||Serial.available()>0);}
  const char* blocked() const {
    if (safetyLock_) return fault_;
    if (!prefKnown_) return "pref-unknown";
    if (!prefOn_) return "pref-off";
    if (!trusted_) return "time-invalid";
    const uint32_t now=millis();
    if (!usbClear(now) || Serial.available()>0) return "usb";
    if (maintenanceMs_ && sleepdetail::elapsed(now,maintenanceSince_)<maintenanceMs_) return "maintenance";
    return blocked_;
  }
  bool restored() const { return wokeValid_; }
  bool prewakeRestored() const {
    return wokeValid_ && wake_==Wake::Timer &&
           sleepdetail::prewakeTarget(previous_.startUs,previous_.targetUs);
  }
  bool prewakeWindow(uint64_t now) const {
    return prewakeRestored()&&now>=previous_.targetUs/sleepdetail::kSecond&&
           now<sleepdetail::nextMinute(previous_.startUs)/sleepdetail::kSecond;
  }
  // Latest genuine GPIO observation; unlike keysAwaiting(), not true merely
  // during normal timer-boot debounce before the first key can be dispatched.
  bool observedKeysPressed() const {return rawLast_!=0;}

  uint32_t sleepSequence() const { return wokeValid_ ? previous_.seq : 0; }
  // Trust the already-validated sequence/wall times only. This is an observed
  // sleep window (includes entry/boot overhead), not measured deep-state time.
  uint64_t restoredSleepWindowMs()const{return wokeValid_&&bootUs_>=previous_.startUs?(bootUs_-previous_.startUs)/1000:0;}
  uint32_t nextSleepSequence() const { return seq_==UINT32_MAX ? 1u : seq_+1u; }
  bool timeValid() const { return trusted_; }
  void activity() { lastActivity_=millis(); grace_=sleepdetail::kKeyWindow; blocked_="grace"; }
  uint32_t maintenanceRemainingMs() const {
    const uint32_t elapsedMs=sleepdetail::elapsed(millis(),maintenanceSince_);
    return elapsedMs<maintenanceMs_ ? maintenanceMs_-elapsedMs : 0;
  }
  void maintenance(uint32_t ms=60000) {
    activity(); maintenanceSince_=millis(); maintenanceMs_=ms>300000?300000:ms;
  }
  const char* wakeReasonLabel() const {
    if (reset_==ESP_RST_DEEPSLEEP) return wake_==Wake::Timer?"timer":wake_==Wake::Keys?"ext1":"deep-other";
    if (reset_==ESP_RST_SW) return "software";
    if (resetKind()==sleepdetail::ResetKind::Warm) return "watchdog";
    if (reset_==ESP_RST_POWERON) return "power-on";
    return "other-reset";
  }
  uint64_t epoch() {
    uint64_t us=0;
    return getTrustedWall(us) ? us / sleepdetail::kSecond : 0;
  }
  bool setEpoch(uint64_t e) {
    if (!sleepdetail::validEpoch(e)) return false;
    uint64_t before=0;
    correctionKnown_=getTrustedWall(before);
    syncCorrection_=correctionKnown_ ? static_cast<int64_t>(e)-static_cast<int64_t>(before/sleepdetail::kSecond):0;
    timeval tv{}; tv.tv_sec=static_cast<time_t>(e); tv.tv_usec=0;
    if (settimeofday(&tv,nullptr)) return false;
    uint64_t nowUs=0;
    if (!getWall(nowUs)) { trusted_=false; source_="none"; refreshEnabled(); fault_="clock-set-readback"; checkpoint(); return false; }
    trusted_=true; lastUs_=nowUs; syncEpoch_=e; source_="explicit"; refreshEnabled(); if (!safetyLock_) fault_="none"; activity(); checkpoint();
    return true;
  }
  bool setEnabled(bool on) {
    if (on) (void)epoch(); // an explicit ON survives until a trustworthy reference returns
    prefKnown_=true; prefOn_=on; safetyLock_=false; refreshEnabled(); sleepdetail::rtcRecord.magic=0; activity();
    if (on) fault_=trusted_?"none":"sync-before-sleep";
    checkpoint();
    return true;
  }
  bool restoreHostPreference(bool on) { return hostPreferenceEligible() && epoch()!=0 && setEnabled(on); }
  // Fast polling only during an observed press, release, or wake arbitration.
  // This does not alter debounce thresholds, chord policy or deep-sleep gating.
  bool keysAwaiting() const { return !keys_.releasedFor(millis(),0); }
  bool menuBackChord() const { return (rawLast_&3u)==3u; }
  uint8_t pollKeys() {
    const uint32_t now=millis(); observeUsb(now);
    const uint8_t raw=readRaw();
    if (raw!=rawLast_) { rawLast_=raw; activity(); }
    // Physical fail-safe: hold MENU+BACK 1.2 seconds. No BOOT/PWR chord required.
    if (raw==3u) {
      if (!chord_) { chord_=true; chordDone_=false; chordSince_=now; }
      if (!chordDone_ && sleepdetail::elapsed(now,chordSince_)>=1200) {
        chordDone_=true; setEnabled(false); fault_="maintenance-chord";
      }
    } else { chord_=false; chordDone_=false; }
    const uint8_t mask=keys_.update(raw,now);
    if (mask) activity();
    return mask;
  }
  // Hardware/panel failure is not a user preference change. Explicit SLEEP ON
  // (after resolving failure) clears this lock. OFF still stores a true OFF.
  void inhibit(const char* why) {
    safetyLock_=true; refreshEnabled(); fault_=why;
    sleepdetail::rtcRecord.magic=0; activity(); checkpoint();
  }
  bool wantsSleep(bool uiIdle,uint64_t renderedEpoch,uint64_t prewakeEpoch=0) {
    const uint32_t now=millis(); observeUsb(now);
    uint64_t us=0;
    sleepdetail::Gate g{};
    g.trusted=getTrustedWall(us); g.enabled=enabled_; g.panelReady=true; g.uiIdle=uiIdle;
    g.keysReleased=keys_.releasedFor(now,80)&&!readRaw();
    g.usbClear=usbClear(now)&&Serial.available()==0;
    g.graceDone=graceDone(now);
    g.nowUs=us; g.renderedEpoch=renderedEpoch; g.prewakeEpoch=prewakeEpoch;
    const bool wants=sleepdetail::sleepTarget(g)!=0;
    blocked_=wants?"panel-preparing":!g.uiIdle?"ui":!g.keysReleased?"keys":!g.usbClear?"usb":
      !g.graceDone?"grace":(!sleepdetail::validEpoch(g.renderedEpoch)||g.renderedEpoch/60!=g.nowUs/sleepdetail::kMinute)?"frame":"minute-boundary";
    return wants;
  }
  // Returns false when awake/deferred/rejected. A successful deep-sleep entry resets
  // the MCU and does not return. renderedEpoch MUST refer to the confirmed glass
  // frame, not merely a requested render. Only Home may be passed as uiIdle.
  bool trySleep(bool panelReady,bool uiIdle,uint64_t renderedEpoch=0,
                void (*beforeEnter)(uint32_t)=nullptr,uint64_t prewakeEpoch=0) {
    const uint32_t now=millis(); observeUsb(now);
    uint64_t us=0;
    const bool trusted=getTrustedWall(us);
    sleepdetail::Gate g{};
    g.enabled=enabled_; g.trusted=trusted; g.panelReady=panelReady; g.uiIdle=uiIdle;
    g.keysReleased=keys_.releasedFor(now,80) && !readRaw();
    g.usbClear=usbClear(now) && Serial.available()==0;
    g.graceDone=graceDone(now);
    g.nowUs=us; g.renderedEpoch=renderedEpoch; g.prewakeEpoch=prewakeEpoch;
    uint64_t target=sleepdetail::sleepTarget(g);
    if (!target) {
      blocked_=!g.panelReady?"panel":!g.uiIdle?"ui":!g.keysReleased?"keys":!g.usbClear?"usb":
        !g.graceDone?"grace":(!sleepdetail::validEpoch(g.renderedEpoch)||g.renderedEpoch/60!=g.nowUs/sleepdetail::kMinute)?"frame":"minute-boundary";
      return false;
    }
    blocked_="entry";

    clearWakeSources();
    if (!configureRtcKeys() ||
        esp_sleep_enable_ext1_wakeup_io(sleepdetail::kRtcMask,ESP_EXT1_WAKEUP_ANY_LOW)!=ESP_OK) {
      fail("ext1-config"); return false;
    }
    if (!rtcKeysHigh() || usbHost() || Serial.available()>0) {
      // A real input raced setup. Stay awake, restore input mode; let polling deliver
      // the still-held key normally (no reset). Don't write a retention record.
      clearWakeSources(); restoreDigitalKeys(); activity(); return false;
    }
    // Optional callback may write only bounded RTC retention / diagnostic records,
    // keyed to this candidate sequence. Never change radio/power/I/O or block.
    const uint32_t nextSeq=nextSleepSequence();
    if (beforeEnter) beforeEnter(nextSeq);
    // Recheck the actual wall clock after mux setup and callback, not a stale
    // timestamp. A callback followed by a rejected sleep has no valid sleep record.
    if (!getTrustedWall(us) || us/sleepdetail::kMinute != renderedEpoch/60) {
      clearWakeSources(); restoreDigitalKeys(); activity(); return false;
    }
    g.nowUs=us;
    const uint64_t rechecked=sleepdetail::sleepTarget(g);
    // If the prewake deadline elapsed during mux/retention work, let the
    // awake loop claim/consume it. Never silently replace that early timer
    // with a minute timer while an immediately due attempt is pending.
    if (rechecked!=target || !rechecked || target<=us || target-us<250000u) {
      clearWakeSources(); restoreDigitalKeys(); return false;
    }
    if (esp_sleep_enable_timer_wakeup(target-us)!=ESP_OK) { fail("timer-config"); return false; }
    if (!rtcKeysHigh() || usbHost() || Serial.available()>0) {
      clearWakeSources(); restoreDigitalKeys(); activity(); return false;
    }
    seq_=nextSeq; checkpoint();
    sleepdetail::rtcRecord=sleepdetail::record(seq_,us,target,syncEpoch_);
    // Unlike esp_deep_sleep_start(), this API can reject sleep if a wake source
    // becomes active before entry. There are no blocking serial writes here.
    const esp_err_t err=esp_deep_sleep_try_to_start();
    (void)err;
    fail("deep-sleep-rejected");
    return false;
  }
  void status() {
    const uint64_t e=epoch();
    // In maintenance use the previous retained timestamps to inspect the actual
    // wake consistency and compare with the next explicit reference time.
    Serial.printf("sleep=%d valid=%d reset=%u wake=%u ext1=%llx wake_record=%d seq=%lu epoch=%llu prev_start_us=%llu prev_target_us=%llu boot_us=%llu sync=%llu correction_known=%d correction_s=%lld usb_host=%d fault=%s pref_known=%d pref=%d time_source=%s blocked=%s host_pref_eligible=%d checkpoint_us=%llu maintenance_ms=%lu reset_label=%s\n",
      enabled_,trusted_,unsigned(reset_),unsigned(wakeCause_),
      static_cast<unsigned long long>(wakeMask_),wokeValid_,
      static_cast<unsigned long>(seq_),static_cast<unsigned long long>(e),
      static_cast<unsigned long long>(wokeValid_?previous_.startUs:0),
      static_cast<unsigned long long>(wokeValid_?previous_.targetUs:0),
      static_cast<unsigned long long>(bootUs_),static_cast<unsigned long long>(syncEpoch_),
      correctionKnown_,static_cast<long long>(syncCorrection_),usbHost(),fault_,prefKnown_,prefOn_,source_,blocked(),hostPreferenceEligible(),static_cast<unsigned long long>(checkpointUs_),
      static_cast<unsigned long>(maintenanceRemainingMs()),wakeReasonLabel());
  }
};
} // namespace lab
#endif // ARDUINO
