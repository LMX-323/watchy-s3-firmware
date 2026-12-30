#include "ancs_transport.hpp"
#include <cassert>
#include <vector>
#include <iostream>
#include <string>
using namespace watchy_ancs;
using watchy_bridge::Note;
namespace {
struct Wire: Link {
    uint32_t epoch=0; unsigned closes=0;
    struct Write {uint16_t handle; std::vector<uint8_t> bytes;};
    std::vector<Write> writes;
    bool discover(uint32_t e) override {epoch=e;return true;}
    bool write(uint32_t e,uint16_t h,const uint8_t* p,size_t n) override {assert(e==epoch);writes.push_back({h,{p,p+n}});return true;}
    void close(uint32_t e) override {assert(e==epoch);++closes;}
};
void start(Session&s){
    Authorization a{};a.userEnabled=a.explicitlyBound=a.peerMatchesBoundIdentity=a.encrypted=a.authenticated=a.bonded=true;a.keyBytes=16;
    assert(s.begin(a,10));Handles h{3,4,20,21,10,11,30};
    s.discovered(s.epoch(),h,20);for(int i=0;i<3;++i)s.writeDone(s.epoch(),true,30+i);
    assert(s.state()==State::Ready);
}
void note(Session&s,uint8_t uid,uint8_t event=0){uint8_t b[]={event,0,4,1,uid,0,0,0};s.incoming(s.epoch(),20,false,b,sizeof b,1000,0);}
void ack(Session&s){s.writeDone(s.epoch(),true,1000);}
void control(Wire&w,uint8_t uid,bool body){
    const std::vector<uint8_t> expected=body?std::vector<uint8_t>{0,uid,0,0,0,1,48,0,3,160,0}:std::vector<uint8_t>{0,uid,0,0,0,0};
    assert(w.writes.back().handle==30&&w.writes.back().bytes==expected);
}
void append(std::vector<uint8_t>&v,uint8_t i,const std::string&s){v.push_back(i);v.push_back(uint8_t(s.size()));v.push_back(0);v.insert(v.end(),s.begin(),s.end());}
std::vector<uint8_t> id(uint8_t uid,const char*app){std::vector<uint8_t> v={0,uid,0,0,0};append(v,0,app);return v;}
std::vector<uint8_t> body(uint8_t uid){std::vector<uint8_t> v={0,uid,0,0,0};append(v,1,"PRIVATE");append(v,3,"SECRET");return v;}
void response(Session&s,const std::vector<uint8_t>&v,size_t begin=0,size_t end=SIZE_MAX){
    for(size_t i=begin;i<v.size()&&i<end;++i)s.incoming(s.epoch(),10,false,&v[i],1,1000,0);
}
void source(Session&s,Wire&w,uint8_t uid,const char*app,uint8_t event=0){
    note(s,uid,event);s.poll(1000);control(w,uid,false);ack(s);response(s,id(uid,app));
}
void check(Session&s,size_t count,const char*latest){assert(s.inbox().count()==count);if(count){Note n{};assert(s.inbox().get(0,n));assert(std::string(n.text)==latest);}}
void defaultHidden(){
    Wire w;Session s(w);start(s);
    source(s,w,1,"com.tencent.xin");const auto n=w.writes.size();s.poll(1000);assert(w.writes.size()==n);check(s,1,"");
    source(s,w,2,"com.tencent.mqq");s.poll(1000);check(s,2,"");
    source(s,w,3,"com.openai.chat");s.poll(1000);check(s,3,"");
    source(s,w,4,"com.other.app");const auto m=w.writes.size();s.poll(1000);assert(w.writes.size()==m);check(s,3,"");
    for(const auto& q:w.writes)if(q.handle==30)assert(q.bytes.size()==6&&q.bytes[5]==0);
}
void explicitPreview(){
    Wire w;Session s(w);start(s);s.setPreview(true);
    source(s,w,1,"com.other.app");const auto m=w.writes.size();s.poll(1000);assert(w.writes.size()==m);check(s,0,"");
    source(s,w,2,"com.tencent.xin");check(s,1,"");s.poll(1000);control(w,2,true);ack(s);response(s,body(2));check(s,1,"PRIVATE: SECRET");
    s.setPreview(false);check(s,1,"");
    source(s,w,3,"com.tencent.mqq");const auto n=w.writes.size();s.poll(1000);assert(w.writes.size()==n);check(s,2,"");
}
void disableBeforeDispatch(){
    Wire w;Session s(w);start(s);s.setPreview(true);
    source(s,w,1,"com.tencent.xin");check(s,1,"");
    s.setPreview(false);s.setPreview(true);const auto n=w.writes.size();s.poll(1000);assert(w.writes.size()==n);check(s,1,"");
}
void disableInFlight(){
    const auto r=body(1);
    // Every fragment split, including before command header and inside title/message.
    for(size_t split=0;split<r.size();++split){
        Wire w;Session s(w);start(s);s.setPreview(true);source(s,w,1,"com.tencent.xin");
        s.poll(1000);control(w,1,true);ack(s);response(s,r,0,split);
        s.setPreview(false);check(s,1,"");s.setPreview(true);response(s,r,split);check(s,1,"");
        source(s,w,2,"com.tencent.mqq");s.poll(1000);control(w,2,true);ack(s);response(s,body(2));check(s,2,"PRIVATE: SECRET");
        Note old{};assert(s.inbox().get(1,old)&&old.text[0]==0);s.setPreview(false);check(s,2,"");
    }
}
void duplicatePreview(){
    Wire w;Session s(w);start(s);s.setPreview(true);
    source(s,w,1,"com.tencent.xin");s.poll(1000);control(w,1,true);ack(s);response(s,body(1));
    check(s,1,"PRIVATE: SECRET");assert(s.takeAlert());
    const auto serial=s.inbox().changeSerial();const auto writes=w.writes.size();
    // Duplicate Add: ignored, no transport or UI changes.
    note(s,1);s.poll(1000);assert(w.writes.size()==writes&&s.inbox().changeSerial()==serial);
    // Duplicate Modified: ID revalidated and body fetched, but no intermediate
    // empty preview or duplicate final content, no serial increment/alert.
    source(s,w,1,"com.tencent.xin",1);check(s,1,"PRIVATE: SECRET");assert(s.inbox().changeSerial()==serial);
    s.poll(1000);control(w,1,true);ack(s);response(s,body(1));
    check(s,1,"PRIVATE: SECRET");assert(s.inbox().changeSerial()==serial&&!s.takeAlert());
    // True Modified: publish exactly once when complete.
    source(s,w,1,"com.tencent.xin",1);check(s,1,"PRIVATE: SECRET");assert(s.inbox().changeSerial()==serial);
    s.poll(1000);control(w,1,true);ack(s);auto changed=body(1);changed.back()='!';
    response(s,changed,0,changed.size()-1);check(s,1,"PRIVATE: SECRET");assert(s.inbox().changeSerial()==serial);
    response(s,changed,changed.size()-1);check(s,1,"PRIVATE: SECRE!");assert(s.inbox().changeSerial()==serial+1&&!s.takeAlert());
    // Identity change: clear old text immediately; never preserve text across a
    // different source; reject non-whitelisted IDs, never request their bodies.
    source(s,w,1,"com.tencent.mqq",1);check(s,1,"");assert(s.inbox().changeSerial()==serial+2);
    s.poll(1000);control(w,1,true);ack(s);response(s,body(1));check(s,1,"PRIVATE: SECRET");
    source(s,w,1,"com.other.untrusted",1);check(s,0,"");const auto noBody=w.writes.size();s.poll(1000);assert(w.writes.size()==noBody);
}
void duplicatePrivacyOff(){
    Wire w;Session s(w);start(s);s.setPreview(true);
    source(s,w,1,"com.tencent.xin");s.poll(1000);control(w,1,true);ack(s);response(s,body(1));check(s,1,"PRIVATE: SECRET");
    const auto serial=s.inbox().changeSerial();
    source(s,w,1,"com.tencent.xin",1);s.poll(1000);control(w,1,true);ack(s);const auto r=body(1);response(s,r,0,11);
    s.setPreview(false);check(s,1,"");assert(s.inbox().changeSerial()==serial+1);
    s.setPreview(true);response(s,r,11);check(s,1,"");assert(s.inbox().changeSerial()==serial+1);
    s.setPreview(false);source(s,w,1,"com.tencent.xin",1);const auto n=w.writes.size();s.poll(1000);
    check(s,1,"");assert(w.writes.size()==n&&s.inbox().changeSerial()==serial+1);
}
void boundedLongAndOverflow(){
    Wire w;Session s(w);start(s);s.setPreview(true);
    // Maximum authorized title/body and fragmented response remain intact.
    source(s,w,1,"com.tencent.xin");s.poll(1000);control(w,1,true);ack(s);
    auto r=std::vector<uint8_t>{0,1,0,0,0};append(r,1,std::string(48,'T'));append(r,3,std::string(160,'M'));
    response(s,r);Note n{};assert(s.inbox().get(0,n)&&std::string(n.text).size()==210);
    // Nine unique allowed sources evict one, report bounded truncation; duplicate never increments count.
    s.setPreview(false);
    for(uint8_t idv=2;idv<=9;idv++)source(s,w,idv,"com.tencent.mqq");
    assert(s.inbox().count()==8&&s.inbox().truncated());
    source(s,w,9,"com.tencent.mqq",1);assert(s.inbox().count()==8&&s.inbox().truncated());
    s.disconnected(s.epoch());assert(!s.inbox().count()&&!s.inbox().truncated());
}
void disconnect(){
    Wire w;Session s(w);start(s);s.setPreview(true);source(s,w,1,"com.tencent.xin");s.poll(1000);control(w,1,true);ack(s);
    const auto e=s.epoch();s.disconnected(e);check(s,0,"");const auto r=body(1);s.incoming(e,10,false,r.data(),r.size(),110,0);
    start(s);source(s,w,2,"com.openai.chat");const auto n=w.writes.size();s.poll(1000);assert(w.writes.size()==n);check(s,1,"");
}
}
int main(){defaultHidden();explicitPreview();disableBeforeDispatch();disableInFlight();disconnect();duplicatePreview();duplicatePrivacyOff();boundedLongAndOverflow();std::cout<<"ANCS privacy: 8 groups PASS, including all 24 in-flight byte splits\n";}
