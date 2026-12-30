#pragma once

// Nonblocking GDEH0154D67 / SSD1681 panel driver for the verified Zhiyu board.
// Only the default full-refresh sequence has prior real-device evidence.
// Partial mode is an explicit experiment, not a release-default waveform.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <initializer_list>

namespace lab {

constexpr size_t D67Stride = 25;
constexpr size_t D67Rows = 200;
constexpr size_t D67FrameBytes = D67Stride * D67Rows;

// Inclusive RAM coordinates, in bytes (X) and pixels (Y).
struct D67Window {
  uint8_t x0, x1, y0, y1;
  bool valid;
  size_t bytes() const {
    return valid ? (size_t(x1) - x0 + 1) * (size_t(y1) - y0 + 1) : 0;
  }
};

inline D67Window d67FullWindow() {
  return D67Window{0, uint8_t(D67Stride - 1), 0, uint8_t(D67Rows - 1), true};
}

inline D67Window d67DirtyWindow(const uint8_t *a, const uint8_t *b) {
  D67Window w{0, 0, 0, 0, false};
  for (size_t y = 0; y < D67Rows; ++y) {
    for (size_t x = 0; x < D67Stride; ++x) {
      const size_t i = y * D67Stride + x;
      if (a[i] == b[i]) continue;
      if (!w.valid) {
        w = D67Window{uint8_t(x), uint8_t(x), uint8_t(y), uint8_t(y), true};
      } else {
        if (x < w.x0) w.x0 = uint8_t(x);
        if (x > w.x1) w.x1 = uint8_t(x);
        if (y < w.y0) w.y0 = uint8_t(y);
        if (y > w.y1) w.y1 = uint8_t(y);
      }
    }
  }
  return w;
}

// IO contract: void begin(), uint32_t now(), bool busyHigh(), void reset(bool),
// void command(uint8_t, std::initializer_list<uint8_t>), void startData(uint8_t),
// void data(uint8_t), void endData(). Only this driver owns SPI during busy().
template<class IO> class BasicD67Panel {
 public:
  // At confirmed 100 kHz SPI, <= 128 data bytes per tick is ~10.24 ms wire time.
  static constexpr unsigned ChunkBytes = 128;
  static constexpr unsigned MaxPartials = 5;
  static constexpr uint32_t MaxPartialAgeMs = 300000;
  static constexpr size_t MaxDirtyBytes = D67FrameBytes / 2;
  enum class Phase : uint8_t {
    Idle, ResetLow, ResetHigh, WaitResetIdle, SoftReset, WaitSoftIdle,
    Configure, WriteOld, WriteNew, StartUpdate, WaitRise, WaitFall,
    StartPowerOff, WaitPowerOffRise, WaitPowerOffFall, Hibernate, Fault
  };

  bool begin() {
    if (initialized_) return !fault();
    io_.begin();
    initialized_ = true;
    // Unknown screen / controller state before first acknowledged refresh.
    return true;
  }
  bool request(const uint8_t *pixels, bool forceFull = false) {
    if (!initialized_ || busy() || fault() || !pixels) return false;
    const D67Window changed = baseline_
      ? d67DirtyWindow(displayed_, pixels) : d67FullWindow();
    if (baseline_ && hibernateIssued_ && !changed.valid && !(forceFull || forceFullNext_)) {
      ++unchangedCount_;
      return true;
    }

    const uint32_t now = io_.now();
    partial_ = allowPartial_ && baseline_ && changed.valid && !forceFull
      && !forceFullNext_ && sinceFull_ < MaxPartials
      && elapsed(now, lastFull_) < MaxPartialAgeMs && changed.bytes() <= MaxDirtyBytes;
    window_ = partial_ ? changed : d67FullWindow();
    forceFullNext_ = false;
    memcpy(pending_, pixels, D67FrameBytes); // renderer may immediately reuse its frame
    hibernateIssued_ = false;
    io_.reset(false);
    mark_ = now;
    phase_ = Phase::ResetLow;
    return true;
  }

  void tick() {
    if (!initialized_ || !busy()) return;
    const uint32_t now = io_.now();
    switch (phase_) {
      case Phase::Idle: case Phase::Fault: return;
      case Phase::ResetLow:
        if (elapsed(now, mark_) >= 10) {
          io_.reset(true);
          advance(Phase::ResetHigh, now);
        }
        return;
      case Phase::ResetHigh:
        if (elapsed(now, mark_) >= 30) advance(Phase::WaitResetIdle, now);
        return;
      case Phase::WaitResetIdle:
        if (!io_.busyHigh()) {
          io_.command(0x12, {});
          advance(Phase::SoftReset, now);
        } else if (elapsed(now, mark_) >= 500) fail("reset-busy");
        return;
      case Phase::SoftReset:
        if (elapsed(now, mark_) >= 15) advance(Phase::WaitSoftIdle, now);
        return;
      case Phase::WaitSoftIdle:
        if (!io_.busyHigh()) advance(Phase::Configure, now);
        else if (elapsed(now, mark_) >= 500) fail("soft-reset-busy");
        return;
      case Phase::Configure:
        if (io_.busyHigh()) { fail("configure-busy"); return; }
        // Preserve real-device-tested default initialization.
        io_.command(0x01, {199, 0, 0});
        io_.command(0x11, {3});
        io_.command(0x44, {0, 24});
        io_.command(0x45, {0, 0, 199, 0});
        io_.command(0x3c, {5});       // border
        io_.command(0x18, {0x80});    // internal temperature sensor, OTP waveform
        io_.command(0x4e, {0});
        io_.command(0x4f, {0, 0});
        // Hibernation/reset must be assumed to discard BOTH controller RAM banks.
        // Experimental partial mode restores both complete frames, not just a
        // rectangle. This ensures unchanged pixels have equal old/new RAM.
        startWrite(partial_ ? 0x26 : 0x24, false);
        phase_ = partial_ ? Phase::WriteOld : Phase::WriteNew;
        return;
      case Phase::WriteOld:
        if (writeChunk(displayed_)) {
          startWrite(0x24);
          phase_ = Phase::WriteNew;
        }
        return;
      case Phase::WriteNew:
        if (writeChunk(pending_)) advance(Phase::StartUpdate, now);
        return;
      case Phase::StartUpdate:
        if (io_.busyHigh()) { fail("update-busy"); return; }
        if (partial_) setWindow(window_);
        io_.command(0x22, {uint8_t(partial_ ? 0xfc : 0xf7)});
        io_.command(0x20, {});
        advance(Phase::WaitRise, now);
        return;
      case Phase::WaitRise:
        waitRise(now, Phase::WaitFall, "refresh-no-busy-rise");
        return;
      case Phase::WaitFall:
        if (!io_.busyHigh()) {
          advance(partial_ ? Phase::StartPowerOff : Phase::Hibernate, now);
        } else if (elapsed(now, mark_) >= 6000) fail("refresh-no-busy-fall");
        return;
      case Phase::StartPowerOff:
        // 0xfc leaves driving voltages on; unlike 0xf7, must power off first.
        if (io_.busyHigh()) { fail("power-off-busy"); return; }
        io_.command(0x22, {0x83});
        io_.command(0x20, {});
        advance(Phase::WaitPowerOffRise, now);
        return;
      case Phase::WaitPowerOffRise:
        waitRise(now, Phase::WaitPowerOffFall, "power-off-no-busy-rise");
        return;
      case Phase::WaitPowerOffFall:
        if (!io_.busyHigh()) advance(Phase::Hibernate, now);
        else if (elapsed(now, mark_) >= 1000) fail("power-off-no-busy-fall");
        return;
      case Phase::Hibernate:
        if (io_.busyHigh()) { fail("hibernate-busy"); return; }
        io_.command(0x10, {1});
        // No MISO on this board. BUSY handshake proves the refresh and (for
        // partial) power-off ended, not the analog image or sleep current.
        memcpy(displayed_, pending_, D67FrameBytes);
        baseline_ = true;
        if (partial_) { ++partialCount_; ++sinceFull_; }
        else { ++fullCount_; sinceFull_ = 0; lastFull_ = now; }
        hibernateIssued_ = true;
        phase_ = Phase::Idle;
        return;
    }
  }

  bool busy() const { return phase_ != Phase::Idle && phase_ != Phase::Fault; }
  bool fault() const { return phase_ == Phase::Fault; }
  bool readyForSleep() const {
    return initialized_ && baseline_ && !busy() && !fault() && hibernateIssued_;
  }
  bool hasFrame() const { return baseline_; }
  // Optional experimental cross-MCU-deep-sleep baseline. Caller owns RTC
  // magic/version/CRC, retention epoch and explicit deep-sleep reset check.
  // Never invoke this merely because a buffer survived a power loss/reset.
  // Unknown age defaults to a full refresh. Retention cannot itself authorize
  // another sleep: a refresh (full or partial) must finish on this boot.
  bool restoreBaseline(const uint8_t *lastAck, uint8_t partialSinceFull,
                       uint32_t ageSinceFullMs = MaxPartialAgeMs) {
    if (!initialized_ || busy() || fault() || baseline_ || hibernateIssued_
        || !lastAck || partialSinceFull > MaxPartials) return false;
    memcpy(displayed_, lastAck, D67FrameBytes);
    baseline_ = true;
    sinceFull_ = partialSinceFull;
    const uint32_t age = ageSinceFullMs < MaxPartialAgeMs
      ? ageSinceFullMs : MaxPartialAgeMs;
    lastFull_ = io_.now() - age;
    return true;
  }
  bool copyBaseline(uint8_t *dst, uint8_t &partialSinceFull,
                    uint32_t *ageSinceFullMs = nullptr) {
    if (!dst || !readyForSleep()) return false;
    memcpy(dst, displayed_, D67FrameBytes);
    partialSinceFull = uint8_t(sinceFull_);
    if (ageSinceFullMs) {
      const uint32_t age = elapsed(io_.now(), lastFull_);
      *ageSinceFullMs = age < MaxPartialAgeMs ? age : MaxPartialAgeMs;
    }
    return true;
  }
  void partialEnabled(bool enable) { allowPartial_ = enable; }
  bool partialEnabled() const { return allowPartial_; }
  void forceFullNext() { forceFullNext_ = true; }
  uint32_t fullCount() const { return fullCount_; }
  uint32_t partialCount() const { return partialCount_; }
  uint32_t unchangedCount() const { return unchangedCount_; }
  const char *lastError() const { return lastError_; }
  D67Window lastWindow() const { return window_; }
  Phase phase() const { return phase_; }
  IO &io() { return io_; } // host tests / diagnostics; don't share physical SPI

 private:
  IO io_{};
  Phase phase_ = Phase::Idle;
  bool initialized_ = false, baseline_ = false, hibernateIssued_ = false;
  bool allowPartial_ = false, partial_ = false, forceFullNext_ = false, writing_ = false;
  uint8_t displayed_[D67FrameBytes]{};
  uint8_t pending_[D67FrameBytes]{};
  size_t offset_ = 0;
  uint32_t mark_ = 0, lastFull_ = 0;
  uint32_t fullCount_ = 0, partialCount_ = 0, unchangedCount_ = 0, sinceFull_ = 0;
  const char *lastError_ = "";
  D67Window window_{0, 0, 0, 0, false};

  static uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }
  void advance(Phase next, uint32_t now) { phase_ = next; mark_ = now; }
  void fail(const char *why) {
    if (writing_) {
      io_.endData();
      writing_ = false;
    }
    // No further commands or reset toggles after BUSY timeout. Display's
    // physical contents and power state are unknown until intentional reboot.
    lastError_ = why;
    baseline_ = false;
    hibernateIssued_ = false;
    phase_ = Phase::Fault;
  }
  void waitRise(uint32_t now, Phase next, const char *error) {
    if (io_.busyHigh()) advance(next, now);
    else if (elapsed(now, mark_) >= 180) fail(error);
  }
  void setWindow(D67Window w) {
    io_.command(0x11, {3});
    io_.command(0x44, {w.x0, w.x1});
    io_.command(0x45, {w.y0, 0, w.y1, 0});
    io_.command(0x4e, {w.x0});
    io_.command(0x4f, {w.y0, 0});
  }
  void startWrite(uint8_t bank, bool setArea = true) {
    if (setArea) setWindow(d67FullWindow());
    offset_ = 0;
    io_.startData(bank);
    writing_ = true;
  }
  bool writeChunk(const uint8_t *frame) {
    size_t end = offset_ + ChunkBytes;
    if (end > D67FrameBytes) end = D67FrameBytes;
    while (offset_ < end) io_.data(uint8_t(~frame[offset_++]));
    if (offset_ != D67FrameBytes) return false;
    io_.endData();
    writing_ = false;
    return true;
  }
};

} // namespace lab

#ifdef ARDUINO
#include <Arduino.h>
#include <SPI.h>
namespace lab {
class D67ArduinoIO {
 public:
  static constexpr int Cs = 33, Dc = 34, Rst = 35, Busy = 36;
  void begin() {
    pinMode(Busy, INPUT);
    // Preserve the order of the previously verified board initialization.
    for (int pin : {Cs, Dc, Rst}) {
      pinMode(pin, OUTPUT);
      digitalWrite(pin, HIGH);
    }
    SPI.begin(47, -1, 48, -1);
  }
  uint32_t now() const { return millis(); }
  bool busyHigh() const { return digitalRead(Busy) == HIGH; }
  void reset(bool high) { digitalWrite(Rst, high ? HIGH : LOW); }
  void command(uint8_t cmd, std::initializer_list<uint8_t> bytes) {
    SPI.beginTransaction(SPISettings(100000, MSBFIRST, SPI_MODE0));
    digitalWrite(Dc, LOW);
    digitalWrite(Cs, LOW);
    SPI.transfer(cmd);
    digitalWrite(Dc, HIGH);
    for (uint8_t b : bytes) SPI.transfer(b);
    endData();
  }
  void startData(uint8_t cmd) {
    SPI.beginTransaction(SPISettings(100000, MSBFIRST, SPI_MODE0));
    digitalWrite(Dc, LOW);
    digitalWrite(Cs, LOW);
    SPI.transfer(cmd);
    digitalWrite(Dc, HIGH);
    digitalWrite(Cs, HIGH);
    digitalWrite(Cs, LOW);
    // Keep CS low and own transaction through successive bounded chunks.
  }
  void data(uint8_t byte) { SPI.transfer(byte); }
  void endData() {
    digitalWrite(Cs, HIGH);
    SPI.endTransaction();
  }
};
using D67Panel = BasicD67Panel<D67ArduinoIO>;
} // namespace lab
#endif // ARDUINO
