// Run the production CTS procedure body with deterministic NimBLE callbacks.
#include "phone_time.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <stdint.h>
struct ble_uuid_t{unsigned id;};struct U{ble_uuid_t u;};
const U kCts={{0x1805}},kCurrentTime={{0x2a2b}},kLocalTime={{0x2a0f}};
static bool same(const ble_uuid_t*a,const ble_uuid_t*b){return a->id==b->id;}
struct ble_gatt_error{int status;};struct ble_gatt_svc{uint16_t start_handle,end_handle;U uuid;};
struct ble_gatt_chr{uint16_t def_handle,val_handle;uint8_t properties;U uuid;};
struct os_mbuf{const uint8_t* data;unsigned len;};struct ble_gatt_attr{uint16_t handle;os_mbuf* om;};
#define OS_MBUF_PKTLEN(om) ((om)->len)
static int os_mbuf_copydata(const os_mbuf* om,int off,int n,void*b){if(off<0||n<0||unsigned(off+n)>om->len)return -1;std::memcpy(b,om->data+off,n);return 0;}
constexpr int BLE_HS_EAPP=9,BLE_HS_EDONE=14,BLE_GATT_CHR_PROP_READ=2;
static uint32_t now=100;static uint32_t millis(){return now;}static bool synced=true;static bool ble_hs_synced(){return synced;}
using SC=int(*)(uint16_t,const ble_gatt_error*,const ble_gatt_svc*,void*);
using CC=int(*)(uint16_t,const ble_gatt_error*,const ble_gatt_chr*,void*);
using RC=int(*)(uint16_t,const ble_gatt_error*,ble_gatt_attr*,void*);
static SC sc=nullptr;static CC cc=nullptr;static RC rc=nullptr;static void* arg=nullptr;static unsigned calls=0,handle=0;static uint16_t connection=0;static int immediate=0;
static int ble_gattc_disc_svc_by_uuid(uint16_t c,const ble_uuid_t*u,SC cb,void*a){assert(u->id==0x1805);connection=c;sc=cb;arg=a;++calls;return immediate;}
static int ble_gattc_disc_all_chrs(uint16_t c,uint16_t start,uint16_t end,CC cb,void*a){assert(start==50&&end==60);connection=c;cc=cb;arg=a;++calls;return immediate;}
static int ble_gattc_read(uint16_t c,uint16_t h,RC cb,void*a){connection=c;handle=h;rc=cb;arg=a;++calls;return immediate;}
enum class State{Off,Ready};struct Sess{State phase=State::Ready;State state()const{return phase;}};
struct NimbleAncs {
 enum class Cts:uint8_t{Idle,Service,Chars,ZoneBefore,Current,ZoneAfter};
 Cts cts_=Cts::Idle;bool ctsInFlight_=false,ctsDisabled_=false,ctsDue_=true,ctsAllowed_=true;
 uint8_t ctsFailures_=0,ctsZone_[2]{},ctsCurrent_[10]{};
 uint16_t ctsStart_=0,ctsEnd_=0,ctsTimeHandle_=0,ctsZoneHandle_=0;
 uint32_t ctsStarted_=0,ctsOpStarted_=0,ctsLast_=0,ctsInterval_=0,ctsTimeMs_=0;
 lab::PhoneTimeSample phoneTime_{};bool closing_=false,operationPending_=false,hostLost_=false,security=true;uint16_t conn_=3;Sess session_{};unsigned released=0;
 bool secure(uint16_t n)const{return security&&n==conn_;}void hostLost(){hostLost_=true;}
 void releaseConnectionIfSafe(){++released;}
 void ctsReset();void retryPhoneTime();void ctsFinish(bool);void ctsPoll();bool takePhoneTime(lab::PhoneTimeSample&);bool ctsCallback(uint16_t);
 static int onCtsService(uint16_t,const ble_gatt_error*,const ble_gatt_svc*,void*);
 static int onCtsChr(uint16_t,const ble_gatt_error*,const ble_gatt_chr*,void*);
 static int onCtsRead(uint16_t,const ble_gatt_error*,ble_gatt_attr*,void*);
};
#include "cts_impl.inc"
const ble_gatt_error ok{0},done{BLE_HS_EDONE};
static void discover(NimbleAncs&a){
 a.ctsPoll();assert(a.ctsInFlight_&&sc);
 ble_gatt_svc svc{50,60,kCts};assert(sc(connection,&ok,&svc,arg)==0);assert(sc(connection,&done,nullptr,arg)==0);
 assert(a.cts_==NimbleAncs::Cts::Chars&&!a.ctsInFlight_);++now;a.ctsPoll();
 ble_gatt_chr ch1{51,52,2,kCurrentTime},ch2{53,54,2,kLocalTime};
 assert(cc(connection,&ok,&ch1,arg)==0);assert(cc(connection,&ok,&ch2,arg)==0);assert(cc(connection,&done,nullptr,arg)==0);
 assert(a.cts_==NimbleAncs::Cts::ZoneBefore&&!a.ctsInFlight_);
}
static void reply(const uint8_t* b,unsigned n){os_mbuf om{b,n};ble_gatt_attr attr{uint16_t(handle),&om};assert(rc(connection,&ok,&attr,arg)==0);}
int main(){
 NimbleAncs a;lab::PhoneTimeSample s;const uint8_t zone[]={32,0},changed[]={28,0},current[]={0xeb,7,1,1,10,0,0,5,0,0};
 discover(a);++now;a.ctsPoll();assert(handle==54);reply(zone,2);++now;a.ctsPoll();assert(handle==52);reply(current,10);++now;a.ctsPoll();assert(handle==54);reply(zone,2);
 assert(a.takePhoneTime(s)&&s.utc==1798768800ull&&!a.takePhoneTime(s)&&a.ctsInterval_==1800000u);
 unsigned c=calls;a.ctsPoll();assert(calls==c);a.retryPhoneTime();now+=15000;a.ctsPoll();assert(calls==c+1);
 // Optional service absent: no fault, first one minute backoff; no fake time.
 assert(sc(connection,&done,nullptr,arg)==0);assert(!a.ctsInFlight_&&!a.operationPending_&&a.ctsInterval_==60000u&&!a.takePhoneTime(s));
 now+=60000;discover(a);++now;a.ctsPoll();reply(zone,2);++now;a.ctsPoll();reply(current,10);++now;a.ctsPoll();reply(changed,2);assert(!a.takePhoneTime(s)&&a.ctsInterval_==900000u);
 // Reconnect resets the procedure and rejects callbacks against closing/old link.
 a.ctsReset();a.conn_=4;discover(a);++now;a.ctsPoll();a.closing_=true;os_mbuf om{zone,2};ble_gatt_attr attr{54,&om};assert(rc(4,&ok,&attr,arg)==BLE_HS_EAPP);assert(a.released==1&&!a.ctsInFlight_&&!a.takePhoneTime(s));
 a.closing_=false;a.conn_=5;a.ctsReset();discover(a);++now;a.ctsPoll();assert(rc(4,&ok,&attr,arg)==BLE_HS_EAPP&&a.ctsInFlight_);reply(zone,2);++now;a.ctsPoll();reply(current,10);now+=4000;a.ctsPoll();reply(zone,2);assert(!a.takePhoneTime(s));
 a.ctsReset();a.security=false;c=calls;a.ctsPoll();assert(calls==c);a.security=true;a.ctsDisabled_=true;a.ctsReset();a.ctsPoll();assert(calls==c);
 std::puts("PASS production CTS asynchronous service/characteristic/read callbacks, UTC, backoff, changed zone, disconnect, stale callback/sample, security/disable");
}
