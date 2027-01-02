#include "quarter_retention.hpp"
#include <cassert>
#include <cstdio>
using namespace lab::d8b;
int main(){
 const uint64_t q=(1700000100ull/900+1)*900;
 RetainedQuarter s;assert(!s.enable(q-60,false));assert(s.enable(q-60,true));
 assert(s.earlyWake(q-60)==q-18&&s.earlyWake(q-18)==0);
 assert(s.claim(q-18,true));assert(!s.journal().magic);assert(s.complete(q-2,75,425,true,true));
 assert(s.holdsAwake(q-1)&&!s.latest(q-1).valid&&!s.journal().magic);
 assert(s.observe(q));const auto first=s.latest(q);
 assert(first.valid&&first.bpm==75&&first.ratio==425&&first.epoch==q);assert(!s.holdsAwake(q));
 auto j=s.journal();RetainedQuarter restored;assert(!restored.restore(j,false,q+60));assert(restored.restore(j,true,q+60));
 assert(restored.latest(q+60).ratio==425);
 assert(!restored.claim(q+900-18,false));assert(!restored.claim(q+900-17,true)); // consume exactly once
 assert(restored.latest(q+900).bpm==75);
 assert(restored.claim(q+1800-18,true));assert(restored.complete(q+1800-2,80,425,false,true));
 assert(restored.latest(q+1800-1).ratio==425);assert(restored.observe(q+1800));assert(restored.latest(q+1800).bpm==80&&!restored.latest(q+1800).ratio);
 assert(restored.claim(q+2700-18,true));assert(!restored.complete(q+2700,85,425,true,true));assert(restored.latest(q+2700).bpm==80);
 assert(restored.observe(q+3600)&&!restored.latest(q+3600).valid);
 assert(restored.claim(q+4500-18,true));assert(!restored.complete(q+4500-2,85,425,true,false));assert(!restored.holdsAwake(q+4500-1));
 assert(!restored.observe(q+4500-3)&&!restored.enabled());
 ++j.ratio;assert(!restored.restore(j,true,q+60)); // torn payload
 assert(!restored.restore(s.journal(),true,q-1)); // wall-clock rollback
 assert(restored.restore(s.journal(),true,q+3700)&&!restored.latest(q+3700).valid);
 puts("PASS quarter retained sample publication, HR-only ratio clear, denied/late/no-stop attempts, RTC trust/CRC/rollback and expiry");
}
