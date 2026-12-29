#include "../Zhiyu/d67_panel.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

struct Cmd {
  uint8_t code;
  std::vector<uint8_t> payload;
};
struct MockIO {
  uint32_t clock = 0, activated = 0;
  unsigned duration = 0;
  uint8_t mode = 0;
  bool stuckReset = false, omitRefreshRise = false, stuckRefreshFall = false;
  bool omitOffRise = false, stuckOffFall = false;
  bool transferOpen = false;
  std::vector<Cmd> log;
  std::vector<bool> resets;
  unsigned transferred = 0;
  void begin() {}
  uint32_t now() const { return clock; }
  bool busyHigh() const {
    if (stuckReset) return true;
    if (!duration) return false;
    uint32_t age = clock - activated;
    if (age < 7) return false;
    if ((mode == 0x83 && stuckOffFall) || (mode != 0x83 && stuckRefreshFall)) return true;
    return age < 7 + duration;
  }
  void reset(bool high) { resets.push_back(high); duration = 0; }
  void command(uint8_t v, std::initializer_list<uint8_t> d) {
    assert(!transferOpen);
    log.push_back(Cmd{v, d});
    if (v == 0x22) mode = *d.begin();
    if (v == 0x20) {
      activated = clock;
      if ((mode == 0x83 && omitOffRise) || (mode != 0x83 && omitRefreshRise)) duration = 0;
      else duration = (mode == 0x83) ? 30 : (mode == 0xfc) ? 50 : 100;
    }
  }
  void startData(uint8_t v) {
    assert(!transferOpen);
    transferOpen = true;
    log.push_back(Cmd{v, {}});
  }
  void data(uint8_t b) {
    assert(transferOpen);
    log.back().payload.push_back(b);
    ++transferred;
  }
  void endData() {
    assert(transferOpen);
    transferOpen = false;
  }
};
using Panel = lab::BasicD67Panel<MockIO>;
using Frame = std::array<uint8_t, lab::D67FrameBytes>;

static void finish(Panel &p) {
  auto &i = p.io();
  for (unsigned it = 0; p.busy() && it < 8000; ++it) {
    assert(!p.readyForSleep());
    unsigned before = i.transferred;
    p.tick();
    assert(i.transferred - before <= Panel::ChunkBytes);
    i.clock += 5;
  }
  assert(!p.busy() && !i.transferOpen);
}
static unsigned count(const MockIO &i, uint8_t code, int first = -1) {
  unsigned n = 0;
  for (const Cmd &c : i.log) {
    if (c.code == code && (first < 0 || (!c.payload.empty() && c.payload[0] == first))) ++n;
  }
  return n;
}
static const Cmd &first(const MockIO &i, uint8_t code) {
  for (const auto &c : i.log) if (c.code == code) return c;
  assert(false);
  return i.log.front();
}
static bool has(const MockIO &i, uint8_t code, std::initializer_list<uint8_t> p) {
  for (const auto &c : i.log)
    if (c.code == code && c.payload == std::vector<uint8_t>(p)) return true;
  return false;
}
static void ready(Panel &p, Frame &f) {
  assert(p.begin() && p.request(f.data()));
  finish(p);
  assert(p.readyForSleep() && p.fullCount() == 1 && !p.fault());
}
static void testsWindows() {
  Frame x{}, y{};
  assert(!lab::d67DirtyWindow(x.data(), y.data()).valid);
  y[0] = 0x80;
  y[lab::D67FrameBytes - 1] = 0x01;
  auto w = lab::d67DirtyWindow(x.data(), y.data());
  assert(w.valid && w.x0 == 0 && w.x1 == 24 && w.y0 == 0 && w.y1 == 199 && w.bytes() == 5000);
  y.fill(0);
  y[37] = 0xff; // X byte=12, Y=1
  w = lab::d67DirtyWindow(x.data(), y.data());
  assert(w.valid && w.x0 == 12 && w.x1 == 12 && w.y0 == 1 && w.y1 == 1 && w.bytes() == 1);
}
static void testsFirstFull() {
  Panel p;
  Frame f{}; f[0] = 0x5A;
  assert(!p.readyForSleep() && !p.request(f.data()));
  p.partialEnabled(true); // unknown baseline is full even with partial enabled
  assert(p.begin() && p.request(f.data()) && p.busy());
  assert(!p.request(f.data())); // no overwriting in-flight frame
  f[0] = 0xff;                  // driver must not use caller's mutated frame
  finish(p);
  const uint8_t expected[] = {0x12,0x01,0x11,0x44,0x45,0x3c,0x18,0x4e,0x4f,0x24,0x22,0x20,0x10};
  auto &i = p.io();
  assert(i.log.size() == sizeof expected);
  for (size_t j = 0; j < sizeof expected; ++j) assert(i.log[j].code == expected[j]);
  assert(i.resets == std::vector<bool>({false,true}));
  assert(first(i, 0x24).payload.size() == lab::D67FrameBytes && first(i, 0x24).payload[0] == 0xa5);
  assert(has(i, 0x22, {0xf7}) && has(i, 0x10, {1}));
  assert(p.readyForSleep() && p.fullCount() == 1 && p.partialCount() == 0);
  f[0] = 0x5a;
  assert(p.request(f.data()) && !p.busy() && p.unchangedCount() == 1);
  p.forceFullNext();
  assert(p.request(f.data()) && p.busy());
  finish(p);
  assert(p.readyForSleep() && p.fullCount() == 2);
}
static void testsPartial() {
  Panel p;
  Frame f{};
  ready(p, f);
  auto &i = p.io();
  i.log.clear();
  f[25*20 + 3] = 0x80;
  f[25*23 + 7] = 0x01;
  p.partialEnabled(true);
  assert(p.request(f.data()));
  finish(p);
  auto w = p.lastWindow();
  assert(w.x0 == 3 && w.x1 == 7 && w.y0 == 20 && w.y1 == 23 && w.bytes() == 20);
  assert(p.readyForSleep() && p.partialCount() == 1 && p.fullCount() == 1);
  const auto &old = first(i, 0x26).payload;
  const auto &cur = first(i, 0x24).payload;
  assert(old.size() == lab::D67FrameBytes && cur.size() == lab::D67FrameBytes);
  for (size_t k = 0; k < old.size(); ++k) {
    assert(old[k] == 0xff);
    assert(cur[k] == uint8_t(~f[k]));
  }
  assert(has(i, 0x44, {3,7}) && has(i, 0x45, {20,0,23,0}));
  assert(has(i, 0x4e, {3}) && has(i, 0x4f, {20,0}));
  assert(count(i, 0x22, 0xfc) == 1 && count(i, 0x22, 0x83) == 1 && count(i, 0x10, 1) == 1);
  // No retained panel RAM is assumed: next partial restores new baseline.
  i.log.clear();
  f[25*20+3] = 0x10;
  assert(p.request(f.data()));
  finish(p);
  assert(first(i, 0x26).payload[25*20 + 3] == uint8_t(~0x80));
  assert(first(i, 0x24).payload[25*20 + 3] == uint8_t(~0x10));
  assert(p.partialCount() == 2);
}
static void testsPeriodicAndOptIn() {
  Panel p;
  Frame f{};
  ready(p, f);
  f[0] = 1;
  assert(p.request(f.data())); finish(p);
  assert(p.fullCount() == 2 && p.partialCount() == 0); // default off
  p.partialEnabled(true);
  for (unsigned k=0;k<Panel::MaxPartials;++k) {
    ++f[0];
    assert(p.request(f.data())); finish(p);
  }
  assert(p.partialCount() == Panel::MaxPartials);
  ++f[0]; assert(p.request(f.data())); finish(p);
  assert(p.fullCount() == 3); // bounded ghosting budget
  f.fill(0x55);
  assert(p.request(f.data())); finish(p);
  assert(p.fullCount() == 4); // excessive dirty area
  p.io().clock += Panel::MaxPartialAgeMs;
  ++f[0]; assert(p.request(f.data())); finish(p);
  assert(p.fullCount() == 5); // age forces full
  p.partialEnabled(false);
  ++f[0]; assert(p.request(f.data())); finish(p);
  assert(p.fullCount() == 6);
}
static void testsRetainedBaseline() {
  Frame f{}, ack{};
  Panel p; ready(p, f); p.partialEnabled(true);
  ++f[1]; assert(p.request(f.data())); finish(p);
  uint8_t count = 99; uint32_t age = 999999999;
  assert(p.copyBaseline(ack.data(), count, &age));
  assert(ack == f && count == 1 && age < Panel::MaxPartialAgeMs);
  assert(!p.restoreBaseline(ack.data(), count, age)); // not over live baseline
  Panel r; r.begin(); r.partialEnabled(true);
  assert(!r.restoreBaseline(ack.data(), 6, age));
  assert(r.restoreBaseline(ack.data(), count, age + 60000));
  assert(!r.readyForSleep() && !r.copyBaseline(ack.data(), count));
  ++f[1]; assert(r.request(f.data())); finish(r);
  assert(r.partialCount() == 1 && r.readyForSleep());
  assert(r.copyBaseline(ack.data(), count, &age) && count == 2);
  Panel unknownAge; unknownAge.begin(); unknownAge.partialEnabled(true);
  assert(unknownAge.restoreBaseline(ack.data(), count)); // no age: full
  ++f[1]; assert(unknownAge.request(f.data())); finish(unknownAge);
  assert(unknownAge.fullCount() == 1 && unknownAge.partialCount() == 0);
  Panel same; same.begin(); same.partialEnabled(true);
  assert(same.restoreBaseline(ack.data(), count, age));
  assert(same.request(ack.data())); finish(same);
  assert(same.fullCount() == 1 && same.partialCount() == 0 && same.readyForSleep());
}
static void testsFaultsAndWrap() {
  Frame f{};
  {
    Panel p; p.begin();
    p.io().stuckReset = true;
    assert(p.request(f.data())); finish(p);
    assert(p.fault() && !p.readyForSleep() && !p.hasFrame());
    assert(strcmp(p.lastError(), "reset-busy") == 0);
    assert(!p.request(f.data()) && !p.begin());
    assert(!has(p.io(), 0x10, {1}));
  }
  {
    Panel p; p.begin();
    p.io().omitRefreshRise = true;
    assert(p.request(f.data())); finish(p);
    assert(p.fault() && strcmp(p.lastError(), "refresh-no-busy-rise") == 0);
    assert(!p.readyForSleep() && !has(p.io(), 0x10, {1}));
  }
  {
    Panel p; p.begin();
    p.io().stuckRefreshFall = true;
    assert(p.request(f.data())); finish(p);
    assert(p.fault() && strcmp(p.lastError(), "refresh-no-busy-fall") == 0);
  }
  {
    Panel p; ready(p, f); p.partialEnabled(true);
    p.io().omitOffRise = true; p.io().log.clear();
    ++f[0]; assert(p.request(f.data())); finish(p);
    assert(p.fault() && strcmp(p.lastError(), "power-off-no-busy-rise") == 0);
    assert(!p.hasFrame() && !p.readyForSleep() && !has(p.io(), 0x10, {1}));
    assert(p.partialCount() == 0);
  }
  {
    Panel p; ready(p, f); p.partialEnabled(true);
    p.io().stuckOffFall = true;
    ++f[0]; assert(p.request(f.data())); finish(p);
    assert(p.fault() && strcmp(p.lastError(), "power-off-no-busy-fall") == 0);
  }
  {
    Panel p; p.io().clock = 0xfffffff0;
    ready(p, f);
    assert(p.io().clock < 10000); // wrapped while resetting or transferring
  }
}

int main() {
  testsWindows(); testsFirstFull(); testsPartial(); testsPeriodicAndOptIn(); testsRetainedBaseline(); testsFaultsAndWrap();
  puts("6/6 groups PASS: dirty bytes, tested full path, partial RAM restoration, periodic/opt-in/full, retained-baseline guard, BUSY faults and clock wrap.");
}
