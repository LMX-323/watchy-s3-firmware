#include "batch_view.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;using namespace lab::ppgbatch;
void check(const Schedule&s,bool ready){watchy::hal::Frame f;auto rep=renderBatch(s,ready,f);printf("phase=%u ok=%d clip=%u missing=%u forbidden=%u\n",unsigned(s.phase()),rep.rendered,rep.clippedPixels,rep.missingStaticGlyphs,rep.forbiddenCalls);assert(rep.rendered);}
int main(){Schedule s;s.arm(1,true,true,false);check(s,false);s.observe(2,false,true);check(s,false);check(s,true);s.startFirst(3,false,true);check(s,true);s.terminal(10003,true);check(s,false);s.written(10503,true);check(s,true);s.stop(Fault::Cancelled);check(s,false);s.arm(20000,true,true,true);s.startFirst(20001,true,true);for(unsigned i=0;i<30;i++){unsigned t=20001+i*60000;s.terminal(t+10000,true);s.written(t+10500,true);if(i!=29)s.startNext(t+60000,true,true);}check(s,true);}
