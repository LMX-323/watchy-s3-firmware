#ifdef WATCHY_EBOOK_PANEL_TEST
#include "d67_panel.hpp"
#include "ebook_refresh.hpp"
#else
#include "../Zhiyu/d67_panel.hpp"
#endif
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
  unsigned transferred = 0,bulkCalls=0;uint32_t spiHz=100000;
  void setClockHz(uint32_t hz){assert(!transferOpen);spiHz=hz;}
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
  void dataBlock(const uint8_t*p,size_t n){assert(n&&n<=512);++bulkCalls;for(size_t i=0;i<n;++i)data(p[i]);}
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
    assert(i.transferred - before <= p.chunkBytes());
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
  assert(p.begin() && p.request(f.data()) && p.busy());
  assert(!p.request(f.data()));
  f[0] = 0xff;
  finish(p);
  const uint8_t expected[] = {0x12,0x01,0x11,0x44,0x45,0x3c,0x18,0x4e,0x4f,0x24,0x22,0x20,0x10};
  auto &i = p.io();
  assert(i.log.size() == sizeof expected);
  for (size_t j = 0; j < sizeof expected; ++j) assert(i.log[j].code == expected[j]);
  assert(i.resets == std::vector<bool>({false,true}));
  assert(first(i, 0x24).payload.size() == lab::D67FrameBytes && first(i, 0x24).payload[0] == 0xa5);
  assert(has(i, 0x22, {0xf7}) && has(i, 0x10, {1}));
  assert(p.readyForSleep() && p.fullCount() == 1 && p.partialCount() == 0);
  assert(!p.controllerRamSynced());
  assert(p.lastTrace().ramBytes == 5000 && p.lastTrace().acknowledged);
  assert(!p.lastTrace().oldKnown && p.lastTrace().waveform==0xf7);
  f[0] = 0x5a;
  assert(p.request(f.data()) && !p.busy() && p.unchangedCount() == 1);
  p.forceFullNext();
  assert(p.request(f.data()) && p.busy()); finish(p);
  assert(p.readyForSleep() && p.fullCount() == 2);
}
static void optIn(Panel &p, Frame &f) {
  p.partialEnabled(true);
  assert(p.request(f.data())); finish(p);
  assert(!p.readyForSleep() && p.controllerRamSynced() && !p.fault());
}
// Model the two physical RAM planes and their window addressing. It validates
// intended byte semantics, not an analog electrophoretic waveform.
struct RamModel {
  std::array<uint8_t,5000> prev{},cur{},glass{};
  unsigned x0=0,x1=24,y0=0,y1=199,mode=0;
  bool previousKnown=false,currentKnown=false,glassKnown=false;
  void invalidate() { previousKnown=currentKnown=false; }
  void consume(const Cmd &c) {
    if(c.code==0x12 || c.code==0x10) invalidate();
    if(c.code==0x44) {x0=c.payload[0];x1=c.payload[1];}
    if(c.code==0x45) {y0=c.payload[0];y1=c.payload[2];}
    if(c.code==0x24 || c.code==0x26) {
      bool whole=x0==0 && x1==24 && y0==0 && y1==199;
      unsigned width=x1-x0+1;
      assert(c.payload.size()==width*(y1-y0+1));
      auto &ram=c.code==0x24?cur:prev;
      for(unsigned k=0;k<c.payload.size();++k)
        ram[(y0+k/width)*25+x0+k%width]=c.payload[k];
      if(whole) (c.code==0x24?currentKnown:previousKnown)=true;
    }
    if(c.code==0x22) mode=c.payload[0];
    if(c.code==0x20 && mode==0xf7) {
      assert(currentKnown);
      glass=cur;glassKnown=true;
    } else if(c.code==0x20 && mode==0xfc) {
      assert(glassKnown && previousKnown && currentKnown && glass==prev);
      for(unsigned y=0;y<200;++y) for(unsigned x=0;x<25;++x) {
        unsigned i=y*25+x;
        if(x>=x0&&x<=x1&&y>=y0&&y<=y1) glass[i]=cur[i];
        else assert(glass[i]==cur[i]); // unchanged bytes, even if refresh window were global
      }
    }
  }
  void inspect(const MockIO &io) {
    for(const auto &c:io.log) consume(c);
  }
  void check(const Frame &frame) {
    assert(previousKnown && currentKnown && glassKnown && prev==cur && cur==glass);
    for(unsigned i=0;i<5000;++i) assert(glass[i]==uint8_t(~frame[i]));
  }
};
static void testsPartial() {
  Panel p;
  Frame f{};
  ready(p, f);
  auto &i=p.io();
  i.log.clear();
  RamModel model;
  optIn(p,f);
  model.inspect(i); model.check(f);
  assert(p.fullCount()==2 && p.partialCount()==0);
  assert(count(i,0x24)==2 && count(i,0x26)==2 && !count(i,0x10,1));
  assert(p.lastTrace().ramBytes==20000);
  i.log.clear();
  unsigned resets=i.resets.size();
  f[25*20 + 3]=0x80;
  f[25*23 + 7]=0x01;
  assert(p.request(f.data())); finish(p);
  auto w=p.lastWindow();
  assert(w.x0==3 && w.x1==7 && w.y0==20 && w.y1==23 && w.bytes()==20);
  assert(!p.readyForSleep() && p.controllerRamSynced() && p.partialCount()==1 && p.fullCount()==2);
  assert(i.resets.size()==resets && !count(i,0x12) && !count(i,0x10));
  assert(count(i,0x24)==2 && count(i,0x26)==1);
  assert(has(i,0x44,{3,7}) && has(i,0x45,{20,0,23,0}));
  assert(has(i,0x4e,{3}) && has(i,0x4f,{20,0}));
  assert(count(i,0x22,0xfc)==1 && count(i,0x22,0x83)==1);
  unsigned n=0, stage=0;
  for (const auto &c:i.log) {
    if(c.code==0x22 && c.payload[0]==0xfc) {assert(stage==1);stage=2;}
    if(c.code==0x22 && c.payload[0]==0x83) {assert(stage==4);stage=5;}
    if(c.code==0x24 || c.code==0x26) {
      assert(c.payload.size()==20);
      assert(c.payload[0]==0x7f && c.payload[19]==0xfe);
      for(unsigned j=1;j<19;++j) assert(c.payload[j]==0xff);
      ++n;
      if(stage==0) {assert(c.code==0x24);stage=1;}
      else if(stage==2) {assert(c.code==0x26);stage=3;}
      else if(stage==3) {assert(c.code==0x24);stage=4;}
      else assert(false);
    }
  }
  assert(n==3 && stage==5);
  model.inspect(i); model.check(f);
  const auto t=p.lastTrace();
  assert(t.acknowledged && t.partial && t.retainedRam && t.oldKnown && t.whiteToBlack==2 && !t.blackToWhite);
  assert(t.ramBytes==60 && t.oldCrc!=t.newCrc && t.newCrc==lab::d67Crc32(f.data()));
  assert(t.newWireCrc==lab::d67Crc32(f.data(),true) && t.refreshRiseMs>0 && t.refreshHighMs>0 && t.powerOffRiseMs>0 && t.powerOffHighMs>0);

  i.log.clear();
  f[25*20+3]=0x10;
  assert(p.request(f.data())); finish(p);
  assert(p.partialCount()==2 && p.lastWindow().bytes()==1);
  assert(p.lastTrace().oldCrc==t.newCrc && p.lastTrace().whiteToBlack==1 && p.lastTrace().blackToWhite==1);
  assert(first(i,0x24).payload==std::vector<uint8_t>({0xef}));
  assert(first(i,0x26).payload==std::vector<uint8_t>({0xef}));
  model.inspect(i); model.check(f);
  assert(p.prepareSleep() && p.readyForSleep() && !p.controllerRamSynced());
  assert(count(i,0x10,1)==1);
  assert(p.prepareSleep() && count(i,0x10,1)==1); // idempotent
  // Same boot, real controller hibernation means the next changed frame must be full.
  f[0]=1; assert(p.request(f.data())); finish(p);
  assert(p.fullCount()==3 && p.partialCount()==2 && !strcmp(p.lastTrace().reason,"ram-unknown"));
}
static void testsPeriodicAndOptIn() {
  Panel p;
  Frame f{};
  ready(p,f);
  ++f[0]; assert(p.request(f.data())); finish(p);
  assert(p.fullCount()==2 && p.partialCount()==0);
  optIn(p,f);
  for (unsigned k=0;k<Panel::MaxPartials;++k) {
    ++f[0]; assert(p.request(f.data())); finish(p);
  }
  assert(p.partialCount()==Panel::MaxPartials);
  ++f[0]; assert(p.request(f.data())); finish(p);
  assert(p.fullCount()==4 && !strcmp(p.lastTrace().reason,"count-limit"));
  f.fill(0x55); assert(p.request(f.data())); finish(p);
  assert(p.fullCount()==5 && !strcmp(p.lastTrace().reason,"area-limit"));
  p.io().clock+=Panel::MaxPartialAgeMs;
  ++f[0]; assert(p.request(f.data())); finish(p);
  assert(p.fullCount()==6 && !strcmp(p.lastTrace().reason,"age-limit"));
  p.partialEnabled(false);
  assert(p.request(f.data())); finish(p); // even unchanged: full recovery
  assert(p.fullCount()==7 && p.readyForSleep() && !p.controllerRamSynced());
}
static void testsRetainedBaselineAndPatterns() {
  Frame f{}, ack{};
  Panel p;
  p.begin(); p.partialEnabled(true);
  assert(!p.restoreBaseline(ack.data(),0,0));
  assert(lab::d67TestPattern(f.data(),0) && p.request(f.data())); finish(p);
  assert(p.fullCount()==1 && !p.readyForSleep());
  for(uint8_t pattern : {1,2,1,3}) {
    assert(lab::d67TestPattern(f.data(),pattern) && p.request(f.data())); finish(p);
    assert(p.lastTrace().partial && p.lastTrace().whiteToBlack+p.lastTrace().blackToWhite>=384);
    assert(p.controllerRamSynced());
  }
  assert(p.partialCount()==4);
  assert(p.prepareSleep() && p.readyForSleep());
  uint8_t count=0;
  assert(!p.copyBaseline(ack.data(),count)); // C2 hard-disabled
  Panel q; q.begin(); q.partialEnabled(true);
  assert(!q.restoreBaseline(f.data(),0,0));
  assert(q.request(f.data())); finish(q);
  assert(q.fullCount()==1 && q.partialCount()==0);
  assert(!lab::d67TestPattern(f.data(),4));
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
    Panel p; ready(p, f); optIn(p,f);
    p.io().omitOffRise = true; p.io().log.clear();
    ++f[0]; assert(p.request(f.data())); finish(p);
    assert(p.fault() && strcmp(p.lastError(), "power-off-no-busy-rise") == 0);
    assert(!p.hasFrame() && !p.readyForSleep() && !has(p.io(), 0x10, {1}));
    assert(p.partialCount() == 0);
  }
  {
    Panel p; ready(p, f); optIn(p,f);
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

static void testsFourGray() {
  Frame f{}, edges{};
  // Black, dark gray, light gray, white, repeated twice (MSB first).
  f[0]=0xcc; edges[0]=0x66;
  lab::BasicD67Panel<MockIO,false> stock;
  assert(stock.begin() && !stock.request(f.data(),false,edges.data()));
  Panel p;
  assert(p.begin() && p.request(f.data(),false,edges.data()));
  f[0]=edges[0]=0;
  finish(p);
  auto &i=p.io();
  const auto &t=p.lastTrace();
  assert(t.acknowledged && t.gray && !t.partial && t.ramBytes==10000);
  assert(p.readyForSleep() && !p.controllerRamSynced());
  assert(count(i,0x32)==1 && count(i,0x26)==1 && count(i,0x24)==1);
  assert(has(i,0x3c,{0}) && has(i,0x22,{0xc7}) && has(i,0x10,{1}));
  assert(!count(i,0x21) && !count(i,0x2c) && !count(i,0x03) && !count(i,0x04));
  const auto &lut=first(i,0x32).payload;
  uint32_t hash=2166136261u;
  for(auto v:lut)hash=(hash^v)*16777619u;
  assert(lut.size()==153 && hash==0x73f17451u);
  const auto &a=first(i,0x24).payload, &b=first(i,0x26).payload;
  assert(a.size()==5000 && b.size()==5000 && a[0]==0x55 && b[0]==0x33);
  assert(lab::d67Crc32(a.data())==t.wire24Crc && lab::d67Crc32(b.data())==t.wire26Crc);

  f[0]=0xcc; edges[0]=0x66;
  assert(p.request(f.data(),false,edges.data()) && !p.busy());
  edges[4999]=1; // change only a low bit, in the final byte
  i.log.clear();
  assert(p.request(f.data(),false,edges.data()) && p.busy()); finish(p);
  assert(first(i,0x24).payload.back()==0xfe && first(i,0x26).payload.back()==0xff);
  i.log.clear();
  assert(p.request(f.data()) && p.busy()); finish(p);
  assert(!t.gray && !count(i,0x32) && has(i,0x22,{0xf7}));
  assert(first(i,0x24).payload==first(i,0x26).payload && p.readyForSleep());
  p.partialEnabled(true);
  assert(!p.request(f.data(),false,edges.data()));
  p.partialEnabled(false);
  lab::d67GrayPattern(f.data(),edges.data());
  i.log.clear();
  assert(p.request(f.data(),false,edges.data())); finish(p);
  for(unsigned j=0;j<4;++j) {
    const unsigned k=100*25+3+6*j;
    assert(first(i,0x24).payload[k]==((j&1)?0xff:0));
    assert(first(i,0x26).payload[k]==((j&2)?0xff:0));
  }
  i.omitRefreshRise=true;
  assert(p.request(f.data(),true,edges.data())); finish(p);
  assert(p.fault() && !p.hasFrame() && !p.readyForSleep() && !t.acknowledged);
}

// Decode the actual SPI payloads, independent of the renderer's ink encoding.
static void decodeFace(const char *src, const char *dest) {
  Frame f{},edges{};
  FILE *in=fopen(src,"rb");
  assert(in && fread(f.data(),1,f.size(),in)==f.size());
  assert(fread(edges.data(),1,edges.size(),in)==edges.size() && fgetc(in)==EOF);
  fclose(in);
  Panel p;
  assert(p.begin() && p.request(f.data(),false,edges.data()));
  finish(p);
  const auto &bw=first(p.io(),0x24).payload, &red=first(p.io(),0x26).payload;
  assert(bw.size()==5000 && red.size()==5000);
  FILE *out=fopen(dest,"wb");
  assert(out);
  fprintf(out,"P5\n200 200\n255\n");
  for(unsigned i=0;i<5000;++i) for(int bit=128;bit;bit>>=1)
    fputc((bw[i]&bit ? 85 : 0)+(red[i]&bit ? 170 : 0),out);
  assert(!fclose(out));
  // Directly verify each emitted bit against framebuffer/edge polarity;
  // fixture-specific image integrity is checked by the script's SHA256.
  for(size_t i=0;i<f.size();++i){
    assert(bw[i]==uint8_t(~(f[i]^edges[i])));
    assert(red[i]==uint8_t(~f[i]));
  }
  assert(p.lastTrace().wire24Crc==lab::d67Crc32(bw.data()));
  assert(p.lastTrace().wire26Crc==lab::d67Crc32(red.data()));
}

static void testsPagePolicy(){
  const lab::D67View menu{lab::D67ViewScope::App,1,0},
      settings{lab::D67ViewScope::App,9,0}, sub{lab::D67ViewScope::App,9,1},
      home{lab::D67ViewScope::Home,0,0};
  Panel p;
  Frame f{};
  assert(p.begin());p.partialEnabled(true);
  assert(p.request(f.data(),false,nullptr,menu));finish(p);
  assert(p.fullCount()==1&&p.controllerRamSynced());
  for(unsigned i=1;i<=260;++i){
    // Full-area inversion models large reverse-selection / same-list paging.
    f.fill(i&1?0xff:0);
    if(i==6)p.io().clock+=Panel::MaxPartialAgeMs+1;
    assert(p.request(f.data(),false,nullptr,menu));finish(p);
    assert(p.fullCount()==1&&p.partialCount()==i);
    assert(p.lastTrace().partial&&p.lastTrace().partialSinceFull==i);
    assert(!strcmp(p.lastTrace().reason,"same-page"));
  }
  assert(p.request(f.data(),false,nullptr,menu)&&!p.busy());
  assert(p.unchangedCount()==1);
  // Even identical pixels on a different actual page require one target full.
  assert(p.request(f.data(),false,nullptr,settings)&&p.busy());finish(p);
  assert(p.fullCount()==2&&!strcmp(p.lastTrace().reason,"page-transition"));
  f[0]^=1;
  assert(p.request(f.data(),false,nullptr,settings));finish(p);
  assert(p.fullCount()==2&&p.lastTrace().partial);
  assert(p.request(f.data(),false,nullptr,sub));finish(p);
  assert(p.fullCount()==3&&!strcmp(p.lastTrace().reason,"page-transition"));
  assert(p.request(f.data(),false,nullptr,sub)&&!p.busy());
  f[0]^=1;
  assert(p.request(f.data(),false,nullptr,sub));finish(p);
  assert(p.lastTrace().partial);
  assert(p.request(f.data(),false,nullptr,settings));finish(p);
  assert(p.fullCount()==4);
  assert(p.request(f.data(),false,nullptr,home));finish(p);
  assert(p.fullCount()==5);
  // Home retains existing count, age, area limits.
  for(unsigned i=0;i<Panel::MaxPartials;++i){
    f[0]^=1;
    assert(p.request(f.data(),false,nullptr,home));finish(p);
    assert(p.lastTrace().partial);
  }
  f[0]^=1;
  assert(p.request(f.data(),false,nullptr,home));finish(p);
  assert(p.fullCount()==6&&!strcmp(p.lastTrace().reason,"count-limit"));
  p.io().clock+=Panel::MaxPartialAgeMs+1; f[0]^=1;
  assert(p.request(f.data(),false,nullptr,home));finish(p);
  assert(!strcmp(p.lastTrace().reason,"age-limit"));
  f.fill(0xff);
  assert(p.request(f.data(),false,nullptr,home));finish(p);
  assert(!strcmp(p.lastTrace().reason,"area-limit"));
  // Mode changes cannot use the same-page exception. Gray cannot be mixed
  // with partial, and post-hibernate RAM must be fully rebuilt.
  assert(p.request(f.data(),false,nullptr,menu));finish(p);
  Frame edge{};
  assert(!p.request(f.data(),false,edge.data(),menu));
  p.partialEnabled(false);
  assert(p.request(f.data(),false,edge.data(),menu));finish(p);
  assert(p.lastTrace().gray&&!p.lastTrace().partial);
  p.partialEnabled(true);
  assert(p.request(f.data(),false,nullptr,menu));finish(p);
  assert(!p.lastTrace().partial&&!strcmp(p.lastTrace().reason,"leave-gray"));
  assert(p.prepareSleep());
  assert(p.readyForSleep());
  f[0]^=1;
  assert(p.request(f.data(),false,nullptr,menu));finish(p);
  assert(!p.lastTrace().partial&&!strcmp(p.lastTrace().reason,"ram-unknown"));
  // Fresh MCU after deep sleep has no trusted baseline/identity.
  Panel wake;
  assert(wake.begin());wake.partialEnabled(true);
  assert(wake.request(f.data(),false,nullptr,menu));finish(wake);
  assert(wake.fullCount()==1&&!strcmp(wake.lastTrace().reason,"no-baseline"));
  puts("PASS page-aware partial: 260 same-page large updates, age/count bypass, identical transitions, settings subpages, home guards, gray and deep safeguards.");
}


static void testsSettingsFamily(){
 using Scope=lab::D67ViewScope;using Family=lab::D67ViewFamily;
 const lab::D67View menu{Scope::App,1,0},root{Scope::App,9,0,Family::Settings},
   computer{Scope::App,9,1,Family::Settings},display{Scope::App,9,2,Family::Settings},
   ble{Scope::App,9,3,Family::Settings},notes{Scope::App,3,0},
   unclassified{Scope::App,9,4},badOtherApp{Scope::App,8,1,Family::Settings};
 Panel p;Frame f{},edge{};assert(p.begin());p.partialEnabled(true);
 assert(p.request(f.data(),false,nullptr,menu));finish(p);
 assert(p.request(f.data(),false,nullptr,root));finish(p);
 assert(p.fullCount()==2&&!strcmp(p.lastTrace().reason,"page-transition"));
 f[0]^=1;assert(p.request(f.data(),false,nullptr,computer)&&p.busy());
 // Until acknowledged the physical/logical baseline is the root, not the in-flight subpage.
 assert(p.displayedView().same(root));
 assert(!p.request(f.data(),false,nullptr,display));
 finish(p);assert(p.partialCount()==1&&p.fullCount()==2&&p.displayedView().same(computer));
 assert(p.lastTrace().view.same(computer)&&p.lastTrace().waveform==0xfc&&!strcmp(p.lastTrace().reason,"same-family"));
 // An exact matching frame is already visible. Logical subpage ACK changes;
 // physical trace remains on original frame, no RAM/activation operations.
 auto commandCount=p.io().log.size();
 assert(p.request(f.data(),false,nullptr,display)&&!p.busy());
 assert(p.unchangedCount()==1&&p.io().log.size()==commandCount);
 assert(p.displayedView().same(display)&&p.lastTrace().view.same(computer));
 f.fill(0xff);p.io().clock+=Panel::MaxPartialAgeMs+1;
 assert(p.request(f.data(),false,nullptr,root));finish(p);
 assert(p.lastTrace().partial&&p.lastTrace().view.same(root)&&!strcmp(p.lastTrace().reason,"same-family"));
 for(unsigned i=0;i<8;i++){f[0]^=1;assert(p.request(f.data(),false,nullptr,i%2?root:computer));finish(p);assert(p.lastTrace().partial);}
 assert(p.fullCount()==2);
 // Even identical Settings-family content must force full for explicit security erase.
 assert(p.request(f.data(),true,nullptr,ble));finish(p);
 assert(p.fullCount()==3&&!strcmp(p.lastTrace().reason,"forced")&&!p.lastTrace().partial);
 p.forceFullNext();assert(p.request(f.data(),false,nullptr,root));finish(p);
 assert(p.fullCount()==4&&!strcmp(p.lastTrace().reason,"forced"));
 // Cross app, unclassified Settings subpage and misclassified different app: full.
 assert(p.request(f.data(),false,nullptr,notes));finish(p);
 assert(p.fullCount()==5&&!strcmp(p.lastTrace().reason,"page-transition"));
 assert(p.request(f.data(),false,nullptr,root));finish(p);
 assert(p.fullCount()==6);
 assert(p.request(f.data(),false,nullptr,unclassified));finish(p);
 assert(p.fullCount()==7);
 assert(p.request(f.data(),false,nullptr,badOtherApp));finish(p);
 assert(p.fullCount()==8);
 assert(p.request(f.data(),false,nullptr,root));finish(p);
 assert(p.fullCount()==9);
 // No same-family exception if partial is off, even equal pixels.
 p.partialEnabled(false);assert(p.request(f.data(),false,nullptr,computer));finish(p);
 assert(p.fullCount()==10&&!p.lastTrace().partial);
 assert(p.request(f.data(),false,nullptr,display));finish(p);
 assert(p.fullCount()==11&&!p.lastTrace().partial);
 // Gray transition full, no concurrent gray and partial, return gray to mono full.
 assert(p.request(f.data(),false,edge.data(),root));finish(p);
 assert(p.lastTrace().gray&&!p.lastTrace().partial);
 p.partialEnabled(true);
 assert(!p.request(f.data(),false,edge.data(),root));
 assert(p.request(f.data(),false,nullptr,computer));finish(p);
 assert(!p.lastTrace().partial&&!strcmp(p.lastTrace().reason,"leave-gray"));
 assert(p.prepareSleep());assert(p.readyForSleep());
 assert(p.request(f.data(),false,nullptr,root));finish(p);assert(!p.lastTrace().partial);
 Panel wake;assert(wake.begin());wake.partialEnabled(true);
 assert(wake.request(f.data(),false,nullptr,root));finish(wake);
 assert(!wake.lastTrace().partial&&!strcmp(wake.lastTrace().reason,"no-baseline"));
 // BUSY failure cannot acknowledge a new view or continue to accept frames.
 wake.io().omitRefreshRise=true;f[0]^=1;
 assert(wake.request(f.data(),false,nullptr,computer));finish(wake);
 assert(wake.fault()&&!wake.hasFrame()&&!wake.lastTrace().acknowledged);
 assert(!wake.request(f.data(),false,nullptr,root));
 puts("PASS Settings family root/subpage/return, equal no-op, ACK identity, age/count/area, privacy/mode/gray/deep/disabled/fault.");
}


static void testsInformationFamily(){
 using S=lab::D67ViewScope;using F=lab::D67ViewFamily;
 const lab::D67View home{S::Home,0,0},w{S::App,10,0,F::Information},detail{S::App,10,1,F::Information},
  cal{S::App,11,0,F::Information},loc{S::App,12,0,F::Information},
  bad{S::App,8,0,F::Information},settings{S::App,9,0,F::Settings};
 assert(w.sameFamily(cal)&&cal.sameFamily(loc)&&w.sameFamily(detail));
 assert(!w.sameFamily(bad)&&!w.sameFamily(settings)&&!w.sameFamily(home));
 Panel p;Frame f{};assert(p.begin());p.partialEnabled(true);
 assert(p.request(f.data(),false,nullptr,home));finish(p);
 assert(p.request(f.data(),false,nullptr,w));finish(p);assert(p.fullCount()==2);
 const lab::D67View pages[]={detail,cal,loc,w};
 p.io().clock+=Panel::MaxPartialAgeMs+1;
 for(unsigned i=0;i<280;++i){f.fill(i%2?0x00:0xff);
  assert(p.request(f.data(),false,nullptr,pages[i%4]));finish(p);
  assert(p.lastTrace().partial&&p.lastTrace().waveform==0xfc);
 }
 assert(p.fullCount()==2);
 assert(p.request(f.data(),true,nullptr,cal));finish(p);assert(p.fullCount()==3&&!p.lastTrace().partial);
 assert(p.request(f.data(),false,nullptr,home));finish(p);assert(p.fullCount()==4);
 assert(p.request(f.data(),false,nullptr,loc));finish(p);assert(p.fullCount()==5);
 assert(p.request(f.data(),false,nullptr,bad));finish(p);assert(p.fullCount()==6);
 assert(p.request(f.data(),false,nullptr,w));finish(p);assert(p.fullCount()==7);
 p.partialEnabled(false);assert(p.request(f.data(),false,nullptr,cal));finish(p);assert(!p.lastTrace().partial);
 puts("PASS Information family: 280 large partial updates, forced privacy clear, home/app transitions, invalid family ID and disabled partial.");
}

static void assertCoverage(const Frame& old,const Frame& target,lab::D67Window bound,const lab::D67WritePlan& plan){
 assert(plan.count&&plan.count<=lab::D67WritePlan::MaxWindows&&plan.bytes()<=bound.bytes());
 for(unsigned y=0;y<200;++y)for(unsigned x=0;x<25;++x){
  if(old[y*25+x]==target[y*25+x])continue;
  bool covered=false;for(unsigned n=0;n<plan.count;++n){auto w=plan.windows[n];
   assert(w.x0>=bound.x0&&w.x1<=bound.x1&&w.y0>=bound.y0&&w.y1<=bound.y1);
   covered|=x>=w.x0&&x<=w.x1&&y>=w.y0&&y<=w.y1;
  }assert(covered);
 }
}
static void testsTransport(){
 using Scope=lab::D67ViewScope;const lab::D67View menu{Scope::App,1,0};
 Panel p;Frame old{},f{},edge{};assert(p.begin());p.partialEnabled(true);
 assert(!p.fastProfile()&&!p.sparseProfile());
 assert(p.request(f.data(),false,nullptr,menu));finish(p);
 auto &io=p.io();assert(io.spiHz==100000&&!io.bulkCalls&&p.lastTrace().burstBytes==128);
 RamModel model;model.inspect(io);model.check(f);
 // Two remote reverse-selection regions: single optical window, exact sparse
 // current-bank prep and full post-sync of both banks, not multiple waveforms.
 for(unsigned y=10;y<30;++y)for(unsigned x=2;x<9;++x)f[y*25+x]=0xff;
 for(unsigned y=110;y<130;++y)for(unsigned x=16;x<23;++x)f[y*25+x]=0xff;
 auto bound=lab::d67DirtyWindow(old.data(),f.data());
 auto plan=lab::d67SparsePlan(old.data(),f.data(),bound);
 assertCoverage(old,f,bound,plan);assert(plan.count==2&&plan.bytes()==280&&bound.bytes()==2520);
 for(bool fast:{false,true}){
  // Explicit profile change invalidates controller baseline and forces one safe
  // full target before the next trial partial. Default/fallback distinct.
  assert(p.configureTransfer(fast,true));assert(!p.controllerRamSynced());
  io.log.clear();assert(p.request(old.data(),false,nullptr,menu));finish(p);
  assert(!p.lastTrace().partial&&p.controllerRamSynced());
  assert(io.spiHz==(fast?400000u:100000u));
  model.inspect(io);model.check(old);io.log.clear();
  assert(p.request(f.data(),false,nullptr,menu)&&p.busy());
  assert(!p.configureTransfer(false,false)); // never change live SPI transaction
  finish(p);const auto t=p.lastTrace();
  assert(t.partial&&t.waveform==0xfc&&t.window.bytes()==bound.bytes());
  assert(t.prewriteWindows==2&&t.prewriteBytes==280&&t.ramBytes==5320);
  assert(count(io,0x22,0xfc)==1&&count(io,0x22,0x83)==1);
  assert(count(io,0x24)==3&&count(io,0x26)==1); // two sparse prep, one full 24 sync
  assert(t.spiHz==(fast?400000u:100000u)&&t.burstBytes==(fast?512:128)&&t.frameMs>0);
  model.inspect(io);model.check(f);
 }
 assert(io.bulkCalls>0);
 // Fallback and rate switch each rebuild trust, gray always baseline clock.
 assert(p.configureTransfer(false,false));io.log.clear();
 assert(p.request(f.data(),false,nullptr,menu));finish(p);
 assert(!p.lastTrace().partial&&p.lastTrace().spiHz==100000);
 assert(!p.fastProfile()&&!p.sparseProfile());
 assert(p.configureTransfer(true,false));p.partialEnabled(false);
 assert(p.request(f.data(),false,edge.data(),menu));finish(p);
 assert(p.lastTrace().gray&&p.lastTrace().spiHz==100000&&p.lastTrace().burstBytes==128);
 // Axis optimization handles horizontally separated boxes as well and
 // falls back on dense/noisy plans; every changed byte always covered.
 Frame horizontal{};
 for(unsigned y=40;y<80;++y){horizontal[y*25+1]=0xaa;horizontal[y*25+22]=0x55;}
 auto b=lab::d67DirtyWindow(old.data(),horizontal.data());auto h=lab::d67SparsePlan(old.data(),horizontal.data(),b);
 assertCoverage(old,horizontal,b,h);assert(h.count==2&&h.bytes()==80);
 uint32_t rng=1;for(unsigned trial=0;trial<150;++trial){
  Frame random{};for(unsigned i=0;i<random.size();++i){rng=rng*1664525+1013904223u;if((rng&127)<trial)random[i]=uint8_t(rng>>24);}
  auto w=lab::d67DirtyWindow(old.data(),random.data());
  if(w.valid)assertCoverage(old,random,w,lab::d67SparsePlan(old.data(),random.data(),w));
 }
 puts("PASS SPI rate/bounded bulk trial, sparse RAM prep, single optical activation, full dual-bank recovery, exact random coverage, gray and rollback.");
}

#ifdef WATCHY_EBOOK_PANEL_TEST
static void testsEbookPolicy(){
 using S=lab::D67ViewScope;
 const lab::D67View grid{S::App,1,0};
 const auto menus=lab::ebookOpticalView(13,false,999);
 const auto ch1=lab::ebookOpticalView(13,true,1);
 const auto ch257=lab::ebookOpticalView(13,true,257);
 const auto plain=lab::ebookOpticalView(13,true,0);
 assert(menus.same(lab::ebookOpticalView(13,false,0)));
 assert(!ch1.same(ch257)&&!menus.same(plain));
 Panel p;Frame f{};assert(p.begin());p.partialEnabled(true);
 auto refresh=[&](lab::D67View v,bool partial,bool force=false){
  unsigned before=p.fullCount();p.io().log.clear();
  assert(p.request(f.data(),force,nullptr,v));finish(p);
  assert(p.lastTrace().partial==partial);
  assert(p.fullCount()==before+(partial?0u:1u));
  assert(count(p.io(),0x22,partial?0xfc:0xf7)==1);
 };
 refresh(grid,false);refresh(menus,false);
 // Full-area and aged updates in any nested reader menu never trigger
 // periodic, area, or partial-count full refresh.
 for(unsigned n=0;n<280;++n){p.io().clock+=Panel::MaxPartialAgeMs+1;f.fill(n%2?0:255);refresh(menus,true);}
 refresh(ch1,false);f[5]^=1;refresh(ch1,true);
 unsigned full=p.fullCount();assert(p.request(f.data(),false,nullptr,ch1)&&!p.busy());assert(p.fullCount()==full);
 f[f.size()-25]^=8;refresh(ch1,true); // bookmark star
 refresh(ch257,false);f[10]^=1;refresh(ch257,true);
 refresh(ch1,false);f[11]^=1;refresh(ch1,true);
 refresh(menus,false);f[12]^=1;refresh(menus,true);
 refresh(plain,false);f.fill(255);refresh(plain,true);
 f.fill(0);p.io().clock+=Panel::MaxPartialAgeMs+1;refresh(plain,true);
 refresh(menus,false);refresh(grid,false);refresh(menus,false);
 f[20]^=1;refresh(menus,false,true); // explicit platform safety force
 p.partialEnabled(false);f[21]^=1;refresh(menus,false);
 puts("PASS reader menus, aged/full-area partials, entry/exit full, 32-bit chapter crossing both directions, blank index, bookmarks, safety overrides.");
}
#endif

int main(int argc, char **argv) {
  #ifdef WATCHY_EBOOK_PANEL_TEST
  testsEbookPolicy();
  #endif
  testsTransport();
  testsSettingsFamily();
  testsInformationFamily();
  testsPagePolicy();
  testsWindows(); testsFirstFull(); testsPartial(); testsPeriodicAndOptIn(); testsRetainedBaselineAndPatterns(); testsFaultsAndWrap();
  puts("6/6 groups PASS: dirty bytes, exact default full, awake two-bank sync and hibernate/reinit, periodic/opt-in/full, C2 disabled and test patterns, BUSY faults and clock wrap.");
  testsFourGray();
  puts("PASS four-gray LUT, RAM polarity, snapshots, low-bit changes, mono recovery, test swatches and BUSY fault.");
  if(argc==3)decodeFace(argv[1],argv[2]);
}
