#pragma once
// Watchy-S3 v0.12 real-device sleep runtime. The portable policy is host-testable.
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
constexpr uint32_t kVersion = 1;

inline bool validEpoch(uint64_t epoch) { return epoch >= kMinEpoch && epoch < kMaxEpoch; }
inline bool validUs(uint64_t us) { return validEpoch(us / kSecond); }
inline bool oneBit(uint8_t mask) { return mask != 0 && (mask & (mask - 1u)) == 0; }
inline uint32_t elapsed(uint32_t now, uint32_t since) { return now - since; } // millis wrap-safe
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
  uint64_t targetUs;  // exact next UTC minute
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
         validUs(r.startUs) && r.targetUs == nextMinute(r.startUs) &&
         r.targetUs > r.startUs && validEpoch(r.syncEpoch) &&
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

class KeyDebounce {
  uint8_t raw_=0, stable_=0, pending_=0;
  uint32_t changed_=0, releasedSince_=0;
  bool known_=false, armed_=false;
public:
  void begin(uint8_t raw, uint8_t latchedWake, uint32_t now) {
    raw_=raw & 15u; stable_=0; changed_=releasedSince_=now;
    known_=false; armed_=false;
    pending_=oneBit(latchedWake) ? latchedWake : 0;
  }
  uint8_t update(uint8_t raw, uint32_t now) {
    raw &= 15u;
    if (raw != raw_) { raw_=raw; changed_=now; }
    if (elapsed(now, changed_) < kDebounce) return 0;
    if (known_ && raw_ == stable_) return 0;
    known_=true; stable_=raw_;
    // A valid EXT1 latch survives a short wake tap released before setup. A held
    // wake key cannot emit a second event until all keys have stably released.
    if (pending_) {
      const uint8_t event=(stable_==0 || stable_==pending_) ? pending_ : 0;
      pending_=0; armed_=(stable_==0);
      if (armed_) releasedSince_=now;
      return event;
    }
    if (!stable_) { armed_=true; releasedSince_=now; return 0; }
    if (!armed_) return 0;
    armed_=false;
    return oneBit(stable_) ? stable_ : 0; // chord is not a navigation event
  }
  bool releasedFor(uint32_t now, uint32_t ms) const {
    return known_ && armed_ && !stable_ && !raw_ && !pending_ &&
           elapsed(now, changed_) >= kDebounce && elapsed(now,releasedSince_) >= ms;
  }
};

struct Gate {
  bool enabled=false, trusted=false, panelReady=false, uiIdle=false;
  bool keysReleased=false, usbClear=false, graceDone=false;
  uint64_t nowUs=0, renderedEpoch=0;
};
inline uint64_t sleepTarget(const Gate& g) {
  if (!g.enabled || !g.trusted || !g.panelReady || !g.uiIdle ||
      !g.keysReleased || !g.usbClear || !g.graceDone || !validUs(g.nowUs) ||
      !validEpoch(g.renderedEpoch) || g.renderedEpoch / 60 != g.nowUs / kMinute) return 0;
  const uint64_t target=nextMinute(g.nowUs);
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
  bool correctionKnown_=false, enabled_=false, trusted_=false, usbSeen_=false;
  bool chord_=false, chordDone_=false, wokeValid_=false;
  uint32_t lastActivity_=0, grace_=sleepdetail::kKeyWindow, usbLast_=0, chordSince_=0;
  uint32_t seq_=0;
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
    if (usbHost() || Serial.available()>0) { usbSeen_=true; usbLast_=now; }
  }
  bool usbClear(uint32_t now) const {
    return !usbHost() && (!usbSeen_ || sleepdetail::elapsed(now,usbLast_)>=sleepdetail::kUsbGuard);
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
  void fail(const char* why) {
    sleepdetail::rtcRecord.magic=0;
    clearWakeSources();
    restoreDigitalKeys();
    enabled_=false; fault_=why; activity();
    // Preserve debounce state: a real key that arrived during sleep setup
    // must be observed as a normal press, rather than suppressed after rejection.
  }
  bool getTrustedWall(uint64_t& us) {
    if (!trusted_) return false;
    if (!getWall(us) || (us<lastUs_ && lastUs_-us>=sleepdetail::kSecond)) {
      trusted_=enabled_=false; fault_="clock-invalid"; sleepdetail::rtcRecord.magic=0;
      return false;
    }
    if (us<lastUs_) us=lastUs_; // small subsecond calibration jitter
    lastUs_=us;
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
    // The record is a single-use sleep intention, never reused after other resets.
    previous_=sleepdetail::rtcRecord; sleepdetail::rtcRecord.magic=0;
    uint64_t nowUs=0;
    wokeValid_=getWall(nowUs) && sleepdetail::restore(previous_,wake_,nowUs,wakeMask_);
    if (wokeValid_) {
      trusted_=enabled_=true; lastUs_=bootUs_=nowUs; seq_=previous_.seq; syncEpoch_=previous_.syncEpoch;
    } else {
      trusted_=enabled_=false; seq_=0; syncEpoch_=0;
      if (reset_==ESP_RST_DEEPSLEEP) fault_="rtc-retention-invalid";
      else fault_="cold-needs-sync";
    }
    clearWakeSources(); restoreDigitalKeys();
    const uint32_t now=millis();
    rawLast_=readRaw();
    keys_.begin(rawLast_,wokeValid_ && wake_==Wake::Keys ? sleepdetail::wakeKeys(wakeMask_) : 0,now);
    lastActivity_=now;
    grace_=wokeValid_ && wake_==Wake::Timer ? sleepdetail::kTimerWindow : sleepdetail::kKeyWindow;
    observeUsb(now);
  }
  bool enabled() const { return enabled_; }
  bool restored() const { return wokeValid_; }
  uint32_t sleepSequence() const { return wokeValid_ ? previous_.seq : 0; }
  uint32_t nextSleepSequence() const { return seq_==UINT32_MAX ? 1u : seq_+1u; }
  bool timeValid() const { return trusted_; }
  void activity() { lastActivity_=millis(); grace_=sleepdetail::kKeyWindow; }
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
    if (!getWall(nowUs)) { trusted_=enabled_=false; fault_="clock-set-readback"; return false; }
    trusted_=true; lastUs_=nowUs; syncEpoch_=e; fault_="none"; activity();
    return true;
  }
  bool setEnabled(bool on) {
    if (on && !epoch()) { fault_="sync-before-sleep"; return false; }
    enabled_=on; sleepdetail::rtcRecord.magic=0; activity();
    if (on) fault_="none";
    return true;
  }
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
  // Returns false when awake/deferred/rejected. A successful deep-sleep entry resets
  // the MCU and does not return. renderedEpoch MUST refer to the confirmed glass
  // frame, not merely a requested render. Only Home may be passed as uiIdle.
  bool trySleep(bool panelReady,bool uiIdle,uint64_t renderedEpoch=0,
                void (*beforeEnter)(uint32_t)=nullptr) {
    const uint32_t now=millis(); observeUsb(now);
    uint64_t us=0;
    const bool trusted=getTrustedWall(us);
    sleepdetail::Gate g{};
    g.enabled=enabled_; g.trusted=trusted; g.panelReady=panelReady; g.uiIdle=uiIdle;
    g.keysReleased=keys_.releasedFor(now,80) && !readRaw();
    g.usbClear=usbClear(now) && Serial.available()==0;
    g.graceDone=sleepdetail::elapsed(now,lastActivity_)>=grace_;
    g.nowUs=us; g.renderedEpoch=renderedEpoch;
    uint64_t target=sleepdetail::sleepTarget(g);
    if (!target) return false;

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
    // Optional callback may write only a bounded RTC display-retention record,
    // keyed to this candidate sequence. Never change radio/power/I/O or block.
    const uint32_t nextSeq=nextSleepSequence();
    if (beforeEnter) beforeEnter(nextSeq);
    // Recheck the actual wall clock after mux setup and callback, not a stale
    // timestamp. A callback followed by a rejected sleep has no valid sleep record.
    if (!getTrustedWall(us) || us/sleepdetail::kMinute != renderedEpoch/60) {
      clearWakeSources(); restoreDigitalKeys(); activity(); return false;
    }
    target=sleepdetail::nextMinute(us);
    if (target<=us || target-us<250000u) {
      clearWakeSources(); restoreDigitalKeys(); return false;
    }
    if (esp_sleep_enable_timer_wakeup(target-us)!=ESP_OK) { fail("timer-config"); return false; }
    if (!rtcKeysHigh() || usbHost() || Serial.available()>0) {
      clearWakeSources(); restoreDigitalKeys(); activity(); return false;
    }
    seq_=nextSeq;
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
    Serial.printf("sleep=%d valid=%d reset=%u wake=%u ext1=%llx wake_record=%d seq=%lu epoch=%llu prev_start_us=%llu prev_target_us=%llu boot_us=%llu sync=%llu correction_known=%d correction_s=%lld usb_host=%d fault=%s\n",
      enabled_,trusted_,unsigned(reset_),unsigned(wakeCause_),
      static_cast<unsigned long long>(wakeMask_),wokeValid_,
      static_cast<unsigned long>(seq_),static_cast<unsigned long long>(e),
      static_cast<unsigned long long>(wokeValid_?previous_.startUs:0),
      static_cast<unsigned long long>(wokeValid_?previous_.targetUs:0),
      static_cast<unsigned long long>(bootUs_),static_cast<unsigned long long>(syncEpoch_),
      correctionKnown_,static_cast<long long>(syncCorrection_),usbHost(),fault_);
  }
};
} // namespace lab
#endif // ARDUINO
