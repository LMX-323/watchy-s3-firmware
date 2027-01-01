#define WATCHY_PPG_BATCH 1
#include "batch_schedule.hpp"
#include "batch_format.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
using namespace lab::ppgbatch;
int main(int argc,char**argv){
 Schedule s;assert(!s.arm(0,false,true,false));assert(s.arm(10,true,true,false));s.observe(20,false,true);assert(s.phase()==Phase::Ready);assert(!s.startFirst(30,false,false));assert(s.startFirst(40,false,true));
 for(unsigned n=1;n<=30;n++){const uint32_t at=40+(n-1)*60000;assert(s.round()==n);assert(s.terminal(at+20000,true));assert(s.written(at+22000,true));if(n<30){assert(!s.due(at+59999));assert(s.due(at+60000));assert(s.startNext(at+60000,false,true));}}
 assert(s.phase()==Phase::Done&&s.saved()==30&&!s.active());
 assert(s.arm(50,true,true,true)&&s.startFirst(60,true,true));s.observe(20560,true,true);assert(s.fault()==Fault::SampleTimeout);
 assert(s.arm(0,true,true,true)&&s.startFirst(1,true,true)&&s.terminal(10001,true));s.observe(22001,true,true);assert(s.fault()==Fault::WriteTimeout);
 assert(s.arm(0,true,true,false));s.observe(1,false,true);s.observe(2,true,true);assert(s.fault()==Fault::Usb);
 assert(s.arm(0,true,true,true)&&s.startFirst(1,true,true));s.observe(200,false,true);assert(s.fault()==Fault::Usb);
 assert(s.arm(0,true,true,true)&&s.startFirst(1,true,true)&&s.terminal(10001,true)&&s.written(10500,true));s.observe(63002,true,true);assert(s.fault()==Fault::Schedule&&!s.startNext(64000,true,true));
 assert(s.arm(0,true,true,true)&&s.startFirst(10,true,true));s.observe(20,true,false);assert(s.fault()==Fault::Unsafe);
 assert(s.arm(0,true,true,true));s.observe(120000,true,true);assert(s.fault()==Fault::ArmTimeout);
 assert(s.arm(0xfffffff0u,true,true,false));s.observe(5,false,true);assert(s.startFirst(6,false,true));assert(s.terminal(20006,true)&&s.written(20106,true));assert(s.due(60006));assert(s.startNext(60006,false,true));
 ppgcap::Capture cap;assert(cap.armBatchTrial(0,false));cap.begin(0,true);cap.add(10,20,100,0,1,0x43,0);cap.addMotion(100,true,true,98,1,2,3);ppgcap::Meta meta{};meta.failure=8;cap.finish(120,true,meta);assert(cap.batchReady());
 uint8_t data[BufferBytes];const auto n=encode(cap,data,sizeof data,0x1234,1,0,1800000000);assert(n==60+18+10+4);assert(crc32(data,n-4)==uint32_t(data[n-4]|uint32_t(data[n-3])<<8|uint32_t(data[n-2])<<16|uint32_t(data[n-1])<<24));
 if(argc>1){FILE*f=fopen(argv[1],"wb");assert(f&&fwrite(data,1,n,f)==n&&fclose(f)==0);}
 cap.clear();assert(!cap.batchReady()&&!encode(cap,data,sizeof data,1,1,0,1));
 assert(cap.armBatchTrial(1,true));cap.begin(2,true);cap.service(3,true);assert(cap.state()==ppgcap::State::Recording);cap.service(4,false);assert(cap.state()==ppgcap::State::Off);
 puts("PASS 30 fixed slots, no catchup, USB/unsafe/timeout/write guards, rollover, verified capture and CRC format");
}
