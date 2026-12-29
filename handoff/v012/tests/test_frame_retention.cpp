#include "../Zhiyu/frame_retention.hpp"
#include <cassert>
#include <cstdio>
using lab::RetainedPanelFrame;
int main(){
  RetainedPanelFrame r;uint32_t age=0;constexpr uint64_t now=1798549200;
  assert(!r.restore(1,now,age));
  r.pixels[4999]=0xa5;
  assert(r.seal(4,3,8000,now));
  assert(r.restore(4,now+62,age)&&age==71000);
  assert(!r.restore(3,now+62,age));
  assert(!r.restore(4,now-1,age));
  assert(r.restore(4,now+600,age)&&age==RetainedPanelFrame::MaxAge);
  r.pixels[4999]^=1;
  assert(!r.restore(4,now+62,age));
  assert(r.seal(5,5,1,now));
  assert(r.restore(5,now,age)&&r.count==5);
  assert(!r.seal(0,1,0,now));
  assert(!r.restore(5,now,age));
  assert(!r.seal(8,6,0,now));
  assert(!r.seal(8,1,0,0));
  assert(r.seal(8,0,0,now));
  r.invalidate();
  assert(!r.restore(8,now,age));
  puts("RTC D67 retention: seq, time, capped age, full count, corrupt pixels, invalidation PASS");
}
