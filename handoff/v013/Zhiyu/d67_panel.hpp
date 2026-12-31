#pragma once

// Nonblocking GDEH0154D67 / SSD1681 panel driver for the verified Zhiyu board.
// Only the default full-refresh sequence has prior real-device evidence.
// Partial mode is an explicit experiment, not a release-default waveform.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <initializer_list>
#include "d67_gray.hpp"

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

// Plan sparse RAM *prewrites*, not multiple optical refreshes. The update
// uses the original minimal bounding window once; both banks are resynced
// across that whole window afterwards, preserving existing C1 semantics.
struct D67WritePlan {
  static constexpr unsigned MaxWindows=8;
  D67Window windows[MaxWindows]{};
  unsigned count=0;
  size_t bytes()const{size_t n=0;for(unsigned i=0;i<count;++i)n+=windows[i].bytes();return n;}
  bool append(D67Window w){if(count>=MaxWindows)return false;windows[count++]=w;return true;}
};
inline D67Window d67Union(D67Window a,D67Window b){
 return {a.x0<b.x0?a.x0:b.x0,a.x1>b.x1?a.x1:b.x1,
         a.y0<b.y0?a.y0:b.y0,a.y1>b.y1?a.y1:b.y1,true};
}
inline D67WritePlan d67SingleWindow(D67Window w){
 D67WritePlan plan{};if(w.valid)plan.append(w);return plan;
}
// Count command/address bytes and CS overhead conservatively; split only
// when the aggregate RAM traffic benefit clearly exceeds extra commands.
inline D67WritePlan d67AxisPlan(const uint8_t*a,const uint8_t*b,D67Window bound,bool rows){
 constexpr size_t overhead=24;
 D67WritePlan plan{};D67Window segment{0,0,0,0,false};
 const unsigned from=rows?bound.y0:bound.x0,to=rows?bound.y1:bound.x1;
 const unsigned orthFrom=rows?bound.x0:bound.y0,orthTo=rows?bound.x1:bound.y1;
 for(unsigned n=from;n<=to;++n){
  D67Window line{0,0,0,0,false};
  for(unsigned o=orthFrom;o<=orthTo;++o){
   const unsigned x=rows?o:n,y=rows?n:o,idx=y*D67Stride+x;
   if(a[idx]==b[idx])continue;
   const D67Window pixel{uint8_t(x),uint8_t(x),uint8_t(y),uint8_t(y),true};
   line=line.valid?d67Union(line,pixel):pixel;
  }
  if(!line.valid)continue;
  if(!segment.valid){segment=line;continue;}
  const auto combined=d67Union(segment,line);
  if(combined.bytes()<=segment.bytes()+line.bytes()+overhead)segment=combined;
  else {if(!plan.append(segment))return d67SingleWindow(bound);segment=line;}
 }
 if(segment.valid&&!plan.append(segment))return d67SingleWindow(bound);
 return plan.count?plan:d67SingleWindow(bound);
}
inline D67WritePlan d67SparsePlan(const uint8_t*a,const uint8_t*b,D67Window bound){
 if(!bound.valid)return {};
 constexpr size_t overhead=24;
 auto best=d67SingleWindow(bound);
 for(bool rows:{true,false}){
  const auto candidate=d67AxisPlan(a,b,bound,rows);
  if(candidate.bytes()+candidate.count*overhead<best.bytes()+best.count*overhead)best=candidate;
 }
 return best;
}

// Renderer uses 1=black; SSD1681 wire uses 0=black, both RAM banks inverted.
inline uint32_t d67Crc32(const uint8_t *frame, bool wire=false) {
  uint32_t crc=0xffffffffu;
  for (size_t i=0;i<D67FrameBytes;++i) {
    crc ^= uint8_t(wire ? ~frame[i] : frame[i]);
    for (unsigned b=0;b<8;++b) crc=(crc>>1) ^ ((crc&1)?0xedb88320u:0u);
  }
  return ~crc;
}
// Page identity is descriptive, not a render revision. Pagination, selection and
// changing app data leave the identity unchanged. Legacy callers retain the
// conservative watchface guardrails by default.
enum class D67ViewScope : uint8_t { Legacy, Home, App, Pattern };
enum class D67ViewFamily : uint8_t { None, Settings, Information };
struct D67View {
  D67ViewScope scope;
  uint8_t page, subpage;
  D67ViewFamily family;
  constexpr D67View(D67ViewScope s,uint8_t p,uint8_t sub,D67ViewFamily f=D67ViewFamily::None)
     :scope(s),page(p),subpage(sub),family(f){}
  bool known() const { return scope != D67ViewScope::Legacy; }
  bool same(const D67View &other) const {
    return scope==other.scope && page==other.page && subpage==other.subpage && family==other.family;
  }
  bool sameFamily(const D67View &other) const {
    // Default-deny. Settings retains only its own page; Information explicitly
    // admits the three stable information page IDs (10..12) and no other app.
    if(scope!=D67ViewScope::App||other.scope!=scope||family!=other.family)return false;
    if(family==D67ViewFamily::Settings)return page==other.page;
    return family==D67ViewFamily::Information&&page>=10&&page<=12&&other.page>=10&&other.page<=12;
  }
};

struct D67Trace {
  bool gray=false;
  uint32_t wire24Crc=0, wire26Crc=0;
  bool partial=false, oldKnown=false, acknowledged=false, retainedRam=false;
  uint8_t waveform=0;
  uint32_t partialSinceFull=0;
  D67View view{D67ViewScope::Legacy,0,0};
  const char *reason="none";
  D67Window window{0,0,0,0,false};
  D67Window dirty{0,0,0,0,false};
  uint32_t oldCrc=0, newCrc=0, oldWireCrc=0, newWireCrc=0;
  uint32_t whiteToBlack=0, blackToWhite=0;
  uint32_t refreshRiseMs=0, refreshHighMs=0, powerOffRiseMs=0, powerOffHighMs=0;
  uint32_t ramBytes=0,spiHz=100000,frameMs=0,ackAtMs=0,prewriteBytes=0;
  uint16_t burstBytes=128;uint8_t prewriteWindows=0;
};
inline void d67InkTransitions(const uint8_t *oldFrame,const uint8_t *newFrame,D67Trace &t) {
  for(size_t i=0;i<D67FrameBytes;++i) {
    uint8_t b=uint8_t(~oldFrame[i] & newFrame[i]);
    uint8_t w=uint8_t(oldFrame[i] & ~newFrame[i]);
    while(b){++t.whiteToBlack; b=uint8_t(b&(b-1));}
    while(w){++t.blackToWhite; w=uint8_t(w&(w-1));}
  }
}
// pattern 0: white field + four static markers. 1/2: swap alternating
// 24x16 black areas at X/Y=(64,64)/(88,64). 3: erase both. Pattern 0->1->2->1->3
// exercises white->black/black->white in exact byte-aligned windows, no UI dependencies.
inline bool d67TestPattern(uint8_t *frame,uint8_t pattern) {
  if (!frame || pattern>3) return false;
  memset(frame,0,D67FrameBytes);
  for(unsigned y : {8u, 182u}) for(unsigned i=0;i<8;++i) {
    frame[(y+i)*D67Stride+1]=0xff;
    frame[(y+i)*D67Stride+23]=0xff;
  }
  if (pattern==1 || pattern==2) {
    unsigned x=pattern==1 ? 8 : 11;
    for(unsigned y=64;y<80;++y) for(unsigned i=0;i<3;++i) frame[y*D67Stride+x+i]=0xff;
  }
  return true;
}

// IO contract: void begin(), uint32_t now(), bool busyHigh(), void reset(bool),
// void command(uint8_t, std::initializer_list<uint8_t>), void startData(uint8_t),
// void data(uint8_t), void dataBlock(const uint8_t*,size_t), void setClockHz(uint32_t),
// void endData(). Only this driver owns SPI during busy().
template<class IO, bool CanGray = true> class BasicD67Panel {
 public:
  // At confirmed 100 kHz SPI, <= 128 data bytes per tick is ~10.24 ms wire time.
  static constexpr unsigned ChunkBytes = 128;
  static constexpr unsigned FastChunkBytes = 512;
  static constexpr uint32_t BaselineHz = 100000, ExperimentalHz = 400000;
  // Volatile, explicit A/B experiment; reverting forces a known full baseline.
  bool configureTransfer(bool fast,bool sparse){
    if(!initialized_||busy()||fault())return false;
    if(fastProfile_!=fast||sparseProfile_!=sparse){
      fastProfile_=fast;sparseProfile_=sparse;forceFullNext_=true;ramSynced_=false;
    }
    return true;
  }
  bool fastProfile()const{return fastProfile_;}
  bool sparseProfile()const{return sparseProfile_;}
  unsigned chunkBytes()const{return fastTransaction_?FastChunkBytes:ChunkBytes;}
  bool streaming()const{
    return phase_==Phase::WriteLut||phase_==Phase::WriteOld||phase_==Phase::WriteNew||
           phase_==Phase::SyncOld||phase_==Phase::SyncNew;
  }
  static constexpr unsigned MaxPartials = 5;
  static constexpr uint32_t MaxPartialAgeMs = 300000;
  static constexpr size_t MaxDirtyBytes = D67FrameBytes / 2;
  enum class Phase : uint8_t {
    Idle, ResetLow, ResetHigh, WaitResetIdle, SoftReset, WaitSoftIdle,
    Configure, WriteLut, WriteOld, WriteNew, StartUpdate, WaitRise, WaitFall,
    SyncOld, SyncNew, StartPowerOff, WaitPowerOffRise, WaitPowerOffFall,
    Hibernate, Fault
  };

  bool begin() {
    if (initialized_) return !fault();
    io_.begin();
    initialized_ = true;
    return true;
  }
  // Optional edge mask = high XOR low ink bit. Snapshot both planes before
  // returning, as the caller may reuse the render buffers during BUSY.
  bool request(const uint8_t *pixels, bool forceFull = false, const uint8_t *edges = nullptr,
               D67View view = {D67ViewScope::Legacy,0,0}) {
    if (!initialized_ || busy() || fault() || !pixels) return false;
    if (edges && (!CanGray || allowPartial_)) return false;
    const bool gray = edges != nullptr;
    const bool transition = baseline_ && gray != displayedGray_;
    // Actual subpage identity and partial-refresh family are separate. Only
    // black/white, retained RAM and an explicitly classified same family can
    // bypass a page-change full refresh; mode/security/fault rules still win.
    const bool sameFamily=baseline_ && allowPartial_ && ramSynced_ && !gray && !transition
        && view.sameFamily(displayedView_);
    const bool pageTransition = baseline_ && (view.known() || displayedView_.known())
        && !view.same(displayedView_) && !sameFamily;
    const bool sameApp = baseline_ && view.scope==D67ViewScope::App
        && (view.same(displayedView_) || sameFamily);
    D67Window changed = baseline_ && !transition ? d67DirtyWindow(displayed_, pixels) : d67FullWindow();
    if (CanGray && gray) {
      for (size_t i=0; i<D67FrameBytes; ++i) pendingLow_[i]=pixels[i]^edges[i];
      if (baseline_ && !transition && memcmp(displayedLow_,pendingLow_,D67FrameBytes))
        changed=d67FullWindow();
    }
    if (baseline_ && !changed.valid && !(forceFull || forceFullNext_ || pageTransition)) {
      // Identical pixels are already visibly acknowledged: record the new
      // logical target without rewriting trace_ (last *physical* transaction).
      displayedView_=view;
      ++unchangedCount_;
      return true;
    }
    const uint32_t now = io_.now();
    const char *reason = gray ? "gray-full" : transition ? "leave-gray"
      : !baseline_ ? "no-baseline" : pageTransition ? "page-transition"
      : forceFull || forceFullNext_ ? "forced"
      : !allowPartial_ ? "disabled" : !ramSynced_ ? "ram-unknown"
      : sameFamily&&!view.same(displayedView_) ? "same-family" : sameApp ? "same-page"
      : sinceFull_ >= MaxPartials ? "count-limit"
      : elapsed(now,lastFull_) >= MaxPartialAgeMs ? "age-limit"
      : changed.bytes()>MaxDirtyBytes ? "area-limit" : "dirty";
    partial_ = !gray && !transition && !pageTransition && allowPartial_ && baseline_ && ramSynced_ && changed.valid && !forceFull
      && !forceFullNext_ && (sameApp || (sinceFull_ < MaxPartials
      && elapsed(now, lastFull_) < MaxPartialAgeMs && changed.bytes() <= MaxDirtyBytes));
    experiment_ = allowPartial_;
    window_ = partial_ ? changed : d67FullWindow();
    trace_=D67Trace{};
    trace_.partial=partial_; trace_.reason=reason; trace_.window=window_; trace_.dirty=changed;
    trace_.gray=gray; trace_.view=view;
    // Gray never adopts an unverified SPI rate. All physical transactions
    // still use the same command, polarity, activation and BUSY sequence.
    fastTransaction_=fastProfile_&&!gray;
    io_.setClockHz(fastTransaction_?ExperimentalHz:BaselineHz);
    trace_.spiHz=fastTransaction_?ExperimentalHz:BaselineHz;trace_.burstBytes=chunkBytes();
    requestedAt_=now;
    if(partial_){
      prewrite_=sparseProfile_?d67SparsePlan(displayed_,pixels,window_):d67SingleWindow(window_);
      preIndex_=0;trace_.prewriteWindows=uint8_t(prewrite_.count);
      trace_.prewriteBytes=uint32_t(prewrite_.bytes());
    }
    trace_.waveform=uint8_t(gray?0xc7:partial_?0xfc:0xf7);
    trace_.oldKnown=baseline_; trace_.retainedRam=ramSynced_;
    trace_.newCrc=d67Crc32(pixels); trace_.newWireCrc=d67Crc32(pixels,true);
    if (CanGray && gray) {
      trace_.wire26Crc=trace_.newWireCrc;
      trace_.wire24Crc=d67Crc32(pendingLow_,true);
    }
    if (baseline_) {
      trace_.oldCrc=d67Crc32(displayed_); trace_.oldWireCrc=d67Crc32(displayed_,true);
      d67InkTransitions(displayed_,pixels,trace_);
    }
    forceFullNext_ = false;
    memcpy(pending_, pixels, D67FrameBytes);
    hibernateIssued_ = false;
    ramSynced_ = false; // in-flight RAM/visible state must not be reused
    if (partial_) {
      if(io_.busyHigh()) { fail("partial-entry-busy"); return false; }
      // Previous/current planes both held the last ACK frame. Only the dirty
      // bytes of current RAM are changed before activation.
      startWrite(0x24,prewrite_.windows[0]);
      phase_=Phase::WriteNew;
    } else {
      io_.reset(false);
      advance(Phase::ResetLow,now);
    }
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
        if (CanGray && trace_.gray) {
          io_.command(0x01, {199,0,0});
          io_.command(0x3c, {0});
          io_.command(0x18, {0x80});
          setWindow(window_);
          io_.startData(0x32);
          writing_=true;
          offset_=0;
          phase_=Phase::WriteLut;
          return;
        }
        // Default full initialization and command sequence are unchanged.
        io_.command(0x01, {199, 0, 0});
        io_.command(0x11, {3});
        io_.command(0x44, {0, 24});
        io_.command(0x45, {0, 0, 199, 0});
        io_.command(0x3c, {5});
        io_.command(0x18, {0x80});
        io_.command(0x4e, {0});
        io_.command(0x4f, {0, 0});
        // On leaving gray explicitly replace both banks with mono data.
        startWrite((experiment_ || displayedGray_) ? 0x26 : 0x24,window_,false);
        phase_ = (experiment_ || displayedGray_) ? Phase::WriteOld : Phase::WriteNew;
        return;
      case Phase::WriteLut:
        if (CanGray) {
          for (unsigned i=0; i<chunkBytes() && offset_<sizeof D67GrayLut; ++i)
            io_.data(D67GrayLut[offset_++]);
          if (offset_==sizeof D67GrayLut) {
            io_.endData(); writing_=false;
            startWrite(0x26,window_);
            phase_=Phase::WriteOld;
          }
        }
        return;
      case Phase::WriteOld:
        if (writeChunk(pending_)) {
          startWrite(0x24,window_);
          phase_ = Phase::WriteNew;
        }
        return;
      case Phase::WriteNew:
        // Inverted (0x24,0x26) bits: 00 black, 10 dark, 01 light, 11 white.
        if (writeChunk(CanGray && trace_.gray ? pendingLow_ : pending_)) {
          if(partial_&&++preIndex_<prewrite_.count)startWrite(0x24,prewrite_.windows[preIndex_]);
          else advance(Phase::StartUpdate, now);
        }
        return;
      case Phase::StartUpdate:
        if (io_.busyHigh()) { fail("update-busy"); return; }
        if (partial_) setWindow(window_);
        io_.command(0x22, {trace_.waveform});
        io_.command(0x20, {});
        advance(Phase::WaitRise, io_.now());
        return;
      case Phase::WaitRise:
        if (io_.busyHigh()) {
          trace_.refreshRiseMs=elapsed(now,mark_);
          advance(Phase::WaitFall,now);
        } else if (elapsed(now,mark_)>=180) fail("refresh-no-busy-rise");
        return;
      case Phase::WaitFall:
        if (!io_.busyHigh()) {
          trace_.refreshHighMs=elapsed(now,mark_);
          if (experiment_) {
            // After waveform finishes, explicitly synchronize both planes
            // to the now-displayed bytes, before any following partial.
            startWrite(0x26,window_);
            phase_=Phase::SyncOld;
          } else advance(Phase::Hibernate,now);
        } else if (elapsed(now, mark_) >= 6000) fail("refresh-no-busy-fall");
        return;
      case Phase::SyncOld:
        if(writeChunk(pending_)) {
          startWrite(0x24,window_);
          phase_=Phase::SyncNew;
        }
        return;
      case Phase::SyncNew:
        if(writeChunk(pending_)) {
          if(partial_) advance(Phase::StartPowerOff,now);
          else finishFrame(now);
        }
        return;
      case Phase::StartPowerOff:
        // OTP 0xfc leaves driving voltages enabled. Disable every time,
        // but keep controller awake (0x10 not issued) to retain both banks.
        if (io_.busyHigh()) { fail("power-off-busy"); return; }
        io_.command(0x22, {0x83});
        io_.command(0x20, {});
        advance(Phase::WaitPowerOffRise, io_.now());
        return;
      case Phase::WaitPowerOffRise:
        if(io_.busyHigh()) {
          trace_.powerOffRiseMs=elapsed(now,mark_);
          advance(Phase::WaitPowerOffFall,now);
        } else if(elapsed(now,mark_)>=180) fail("power-off-no-busy-rise");
        return;
      case Phase::WaitPowerOffFall:
        if (!io_.busyHigh()) {
          trace_.powerOffHighMs=elapsed(now,mark_);
          finishFrame(now);
        } else if (elapsed(now, mark_) >= 1000) fail("power-off-no-busy-fall");
        return;
      case Phase::Hibernate:
        if (io_.busyHigh()) { fail("hibernate-busy"); return; }
        io_.command(0x10, {1});
        hibernateIssued_ = true;
        ramSynced_=false;
        if(!trace_.acknowledged) finishFrame(now);
        else phase_=Phase::Idle;
        return;
    }
  }

  bool busy() const { return phase_ != Phase::Idle && phase_ != Phase::Fault; }
  bool fault() const { return phase_ == Phase::Fault; }
  bool readyForSleep() const {
    return initialized_ && baseline_ && !busy() && !fault() && hibernateIssued_;
  }
  // Call only after non-panel sleep guards pass. Synchronous command only,
  // no extra BUSY measurement (no MISO); HV already off after acknowledged update.
  bool prepareSleep() {
    if (readyForSleep()) return true;
    if (!initialized_ || !baseline_ || busy() || fault()) return false;
    if(io_.busyHigh()) {fail("hibernate-entry-busy"); return false;}
    io_.command(0x10,{1});
    hibernateIssued_=true;
    ramSynced_=false;
    return readyForSleep();
  }
  bool hasFrame() const { return baseline_; }
  bool controllerRamSynced() const { return ramSynced_; }
  // C2 hard-disabled after real V0.12 C1 ghosting: never re-adopt RTC image.
  bool restoreBaseline(const uint8_t *, uint8_t, uint32_t=MaxPartialAgeMs) { return false; }
  bool copyBaseline(uint8_t *, uint8_t &, uint32_t * =nullptr) { return false; }
  void partialEnabled(bool enable) {
    if (allowPartial_!=enable) {
      forceFullNext_=true;
      allowPartial_=enable;
    }
  }
  bool partialEnabled() const { return allowPartial_; }
  void forceFullNext() { forceFullNext_ = true; }
  uint32_t fullCount() const { return fullCount_; }
  uint32_t partialCount() const { return partialCount_; }
  uint32_t unchangedCount() const { return unchangedCount_; }
  const char *lastError() const { return lastError_; }
  D67Window lastWindow() const { return window_; }
  const D67Trace &lastTrace() const { return trace_; }
  const D67View &displayedView() const { return displayedView_; } // valid only with hasFrame()
  Phase phase() const { return phase_; }
  IO &io() { return io_; }

 private:
  IO io_{};
  Phase phase_ = Phase::Idle;
  bool initialized_ = false, baseline_ = false, hibernateIssued_ = false;
  bool allowPartial_ = false, partial_ = false, forceFullNext_ = false, writing_ = false;
  bool experiment_=false, ramSynced_=false;
  bool fastProfile_=false,sparseProfile_=false,fastTransaction_=false;
  D67WritePlan prewrite_{};unsigned preIndex_=0;uint32_t requestedAt_=0;
  bool displayedGray_=false;
  D67View displayedView_{D67ViewScope::Legacy,0,0};
  uint8_t pendingLow_[CanGray ? D67FrameBytes : 1]{};
  uint8_t displayedLow_[CanGray ? D67FrameBytes : 1]{};
  uint8_t displayed_[D67FrameBytes]{};
  uint8_t pending_[D67FrameBytes]{};
  size_t offset_ = 0;
  uint32_t mark_ = 0, lastFull_ = 0;
  uint32_t fullCount_ = 0, partialCount_ = 0, unchangedCount_ = 0, sinceFull_ = 0;
  const char *lastError_ = "";
  D67Window window_{0, 0, 0, 0, false}, writeWindow_{0,0,0,0,false};
  D67Trace trace_{};

  static uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }
  void advance(Phase next, uint32_t now) { phase_ = next; mark_ = now; }
  void fail(const char *why) {
    if (writing_) {io_.endData(); writing_=false;}
    lastError_=why;
    baseline_=false;
    hibernateIssued_=false;
    ramSynced_=false;
    trace_.acknowledged=false;
    allowPartial_=false;
    phase_=Phase::Fault;
  }
  void finishFrame(uint32_t now) {
    memcpy(displayed_,pending_,D67FrameBytes);
    displayedGray_=trace_.gray; displayedView_=trace_.view;
    if (CanGray && displayedGray_) memcpy(displayedLow_,pendingLow_,D67FrameBytes);
    baseline_=true;
    if(partial_) {++partialCount_; ++sinceFull_;}
    else {++fullCount_; sinceFull_=0; lastFull_=now;}
    trace_.partialSinceFull=sinceFull_;
    trace_.frameMs=elapsed(now,requestedAt_);trace_.ackAtMs=now;
    trace_.acknowledged=true;
    ramSynced_=experiment_ && !hibernateIssued_;
    phase_=Phase::Idle;
    if(!allowPartial_ && !hibernateIssued_) prepareSleep();
  }
  void setWindow(D67Window w) {
    io_.command(0x11, {3});
    io_.command(0x44, {w.x0, w.x1});
    io_.command(0x45, {w.y0, 0, w.y1, 0});
    io_.command(0x4e, {w.x0});
    io_.command(0x4f, {w.y0, 0});
  }
  void startWrite(uint8_t bank,D67Window w,bool setArea=true) {
    if(setArea) setWindow(w);
    writeWindow_=w;
    offset_=0;
    io_.startData(bank);
    writing_=true;
  }
  bool writeChunk(const uint8_t *frame) {
    const size_t width=size_t(writeWindow_.x1)-writeWindow_.x0+1;
    const size_t total=writeWindow_.bytes();
    size_t end=offset_+chunkBytes();
    if(end>total) end=total;
    if(fastTransaction_){
      // One bounded bulk transfer keeps the legacy inverted byte order and CS
      // transaction lifetime but removes per-byte Arduino SPI call overhead.
      uint8_t block[FastChunkBytes];size_t n=0;
      while(offset_<end){
        const size_t i=(size_t(writeWindow_.y0)+offset_/width)*D67Stride+writeWindow_.x0+offset_%width;
        block[n++]=uint8_t(~frame[i]);++offset_;
      }
      io_.dataBlock(block,n);trace_.ramBytes+=uint32_t(n);
    }else while(offset_<end) {
      size_t i=(size_t(writeWindow_.y0)+offset_/width)*D67Stride+writeWindow_.x0+offset_%width;
      io_.data(uint8_t(~frame[i])); ++offset_; ++trace_.ramBytes;
    }
    if(offset_!=total) return false;
    io_.endData(); writing_=false;
    return true;
  }
};

} // namespace lab

#ifdef ARDUINO
#include <Arduino.h>
#include <SPI.h>
namespace lab {
class D67ArduinoIO {
  uint32_t clockHz_=100000;
 public:
  void setClockHz(uint32_t hz){clockHz_=hz==400000?400000:100000;}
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
    SPI.beginTransaction(SPISettings(clockHz_, MSBFIRST, SPI_MODE0));
    digitalWrite(Dc, LOW);
    digitalWrite(Cs, LOW);
    SPI.transfer(cmd);
    digitalWrite(Dc, HIGH);
    for (uint8_t b : bytes) SPI.transfer(b);
    endData();
  }
  void startData(uint8_t cmd) {
    SPI.beginTransaction(SPISettings(clockHz_, MSBFIRST, SPI_MODE0));
    digitalWrite(Dc, LOW);
    digitalWrite(Cs, LOW);
    SPI.transfer(cmd);
    digitalWrite(Dc, HIGH);
    digitalWrite(Cs, HIGH);
    digitalWrite(Cs, LOW);
    // Keep CS low and own transaction through successive bounded chunks.
  }
  void data(uint8_t byte) { SPI.transfer(byte); }
  void dataBlock(const uint8_t* p,size_t n){SPI.writeBytes(p,uint32_t(n));}
  void endData() {
    digitalWrite(Cs, HIGH);
    SPI.endTransaction();
  }
};
#ifdef WATCHY_D67_FACE_D
using D67Panel = BasicD67Panel<D67ArduinoIO, true>;
#else
using D67Panel = BasicD67Panel<D67ArduinoIO, false>;
#endif
} // namespace lab
#endif // ARDUINO
