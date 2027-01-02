#include "quarter_schedule.hpp"
#include <cassert>
using namespace lab::d8b;
int main(){
 uint64_t t=1700000100; t=(t/900+1)*900; Schedule s;
 assert(!s.enable(t-60,false));assert(s.enable(t-60,true));
 assert(s.earlyWake(t-60)==t-18);
 assert(!s.claim(t-19,true));assert(s.claim(t-18,true));
 assert(!s.claim(t-17,true));assert(s.complete(t-2,75,true));assert(s.visible==0&&s.holdsAwake(t-1));
 assert(s.observe(t)&&s.visible==75&&!s.holdsAwake(t));
 assert(!s.claim(t+900-18,false));assert(!s.claim(t+900-17,true));
 assert(s.visible==75);assert(s.claim(t+1800-18,true));
 assert(!s.complete(t+1800,80,true)&&s.visible==0);
 assert(s.observe(t+1801));assert(!s.observe(t+1799)&&!s.enabled);
 assert(s.enable(t-10,true)&&s.quarter==t+900);
 assert(!s.claim(t+899-10,true)); // late slot must be skipped; no catch-up
}
