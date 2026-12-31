#pragma once
#include <cstdint>
namespace timing {
enum class Page:uint8_t{List,Countdown,Stopwatch,Alarm};
enum class Event:uint8_t{None,Countdown,Alarm,Both};
struct Journal {
 uint32_t magic,crc,remaining,elapsed,preset;
 uint64_t wall,alarm;
 uint16_t alarmMinute,timerCarry,watchCarry;uint8_t flags,event,notified;
};
inline uint32_t digest(const Journal& j){
 uint32_t h=2166136261u;auto add=[&](uint64_t v){for(unsigned i=0;i<8;++i){h^=uint8_t(v>>(8*i));h*=16777619u;}};
 add(j.remaining);add(j.elapsed);add(j.preset);add(j.wall);add(j.alarm);add(j.alarmMinute);add(j.timerCarry);add(j.watchCarry);add(j.flags);add(j.event);add(j.notified);return h;
}
inline bool wallValid(uint64_t t){return t>=1735689600ULL&&t<4102444800ULL;}
class Runtime {
 Journal j_{};uint32_t last_=0;bool initialized_=false;
 Page page_=Page::List;uint8_t focus_=0;
 static constexpr uint32_t Limit=86400;
 static constexpr uint8_t Timer=1,Watch=2,Alarm=4;
 static constexpr uint32_t Magic=0x54494D31;
 void signal(Event e){j_.event|=uint8_t(e);j_.notified&=~uint8_t(e);}
 void advance(uint64_t tm,uint64_t sw){
  if(j_.flags&Timer){if(tm>=j_.remaining){j_.remaining=0;j_.flags&=~Timer;signal(Event::Countdown);}else j_.remaining-=uint32_t(tm);}
  if(j_.flags&Watch){uint32_t remain=Limit-j_.elapsed;if(sw>=remain){j_.elapsed=Limit;j_.flags&=~Watch;}else j_.elapsed+=uint32_t(sw);}
 }
public:
 void restore(const Journal& r,bool trusted,uint64_t wall,uint32_t ms){
  j_=Journal{};j_.preset=300;j_.alarmMinute=420;j_.remaining=j_.preset;j_.timerCarry=0;last_=ms;initialized_=true;page_=Page::List;focus_=0;
  if(trusted&&r.magic==Magic&&r.crc==digest(r)&&wallValid(r.wall)&&wallValid(wall)&&wall>=r.wall&&wall-r.wall<=180&&
     r.preset>=60&&r.preset<=Limit&&r.remaining<=r.preset&&r.elapsed<=Limit&&r.alarmMinute<1440&&r.timerCarry<1000&&r.watchCarry<1000&&r.flags<=7&&r.event<=3&&r.notified<=3&&(r.notified&r.event)==r.notified&&
     (!(r.flags&Timer)||r.remaining)&&(!(r.flags&Alarm)||(wallValid(r.alarm)&&r.alarm>=r.wall&&r.alarm-r.wall<=Limit))){
    j_=r;advance(wall-r.wall,wall-r.wall);if((j_.flags&Alarm)&&wall>=j_.alarm){j_.flags&=~Alarm;signal(Event::Alarm);}
  }
  j_.wall=wallValid(wall)?wall:0;
 }
 void tick(uint64_t wall,uint32_t ms){
  if(!initialized_){restore(Journal{},false,wall,ms);return;}
  const uint32_t delta=ms-last_;last_=ms;
  // Millis wraps naturally; a discontinuity is rejected rather than fabricating elapsed time.
  const uint64_t t=uint64_t(delta)+j_.timerCarry,w=uint64_t(delta)+j_.watchCarry;
  const uint64_t seconds=delta/1000u;
  if(delta<=3600000u){ if(running())j_.timerCarry=uint16_t(t%1000u); if(watching())j_.watchCarry=uint16_t(w%1000u); advance(t/1000u,w/1000u); }else {j_.flags&=~(Timer|Watch);j_.timerCarry=j_.watchCarry=0;}
  if(j_.flags&Alarm){
    if(!wallValid(wall)||!wallValid(j_.wall)||wall<j_.wall||wall-j_.wall>seconds+3u){j_.flags&=~Alarm;}
    else if(wall>=j_.alarm){j_.flags&=~Alarm;signal(Event::Alarm);}
  }
  j_.wall=wallValid(wall)?wall:0;
 }
 Journal journal()const{auto r=j_;r.magic=Magic;r.crc=digest(r);return r;}
 Page page()const{return page_;}
 uint8_t focus()const{return focus_;}
 Event event()const{return Event(j_.event);}
 void acknowledge(){j_.event=0;j_.notified=0;}
 bool notificationPending()const{return (j_.event&~j_.notified)!=0;}
 void markNotification(){j_.notified=j_.event;}
 uint32_t remaining()const{return j_.remaining;}
 uint32_t preset()const{return j_.preset;}
 uint32_t elapsed()const{return j_.elapsed;}
 uint16_t alarmMinute()const{return j_.alarmMinute;}
 uint64_t alarmTarget()const{return j_.alarm;}
 bool running()const{return (j_.flags&Timer)!=0;}
 bool watching()const{return (j_.flags&Watch)!=0;}
 bool armed()const{return (j_.flags&Alarm)!=0;}
 void enter(){page_=Page::List;focus_=0;}
 // Key order matches board bit masks: Menu=1 Back=2 Up=4 Down=8.
 // false means leave timing app via existing navigation.
 bool press(uint8_t key,uint64_t wall,int32_t offset){
  if(j_.event)return true; // only the acknowledged actual alert frame can dismiss it
  if(page_==Page::List){
   if(key==2)return false;
   if(key==1)page_=Page(focus_+1);
   else if(key==4)focus_=(focus_+2)%3;
   else if(key==8)focus_=(focus_+1)%3;
  }else if(key==2)page_=Page::List;
  else if(page_==Page::Countdown){
   if(key==1){
    if(running())j_.flags&=~Timer;
    else {if(!j_.remaining){j_.remaining=j_.preset;j_.timerCarry=0;}j_.flags|=Timer;}
   }else if(!running()){
    if(key==4&&j_.preset<Limit)j_.preset+=60;
    if(key==8&&j_.preset>60)j_.preset-=60;
    j_.remaining=j_.preset;j_.timerCarry=0;
   }
  }else if(page_==Page::Stopwatch){
   if(key==1){if(watching())j_.flags&=~Watch;else if(j_.elapsed<Limit){j_.flags|=Watch;}}
   else if(key==4&&!watching()){j_.elapsed=0;j_.watchCarry=0;}
  }else if(page_==Page::Alarm){
   if(key==1){
    if(armed())j_.flags&=~Alarm;
    else if(wallValid(wall)&&offset>=-50400&&offset<=50400){
     const uint64_t local=uint64_t(int64_t(wall)+offset);
     uint64_t t=(local/86400)*86400+uint64_t(j_.alarmMinute)*60;
     if(t<=local)t+=86400;
     j_.alarm=uint64_t(int64_t(t)-offset);if(wallValid(j_.alarm))j_.flags|=Alarm;
    }
   }else if(!armed()){
    if(key==4)j_.alarmMinute=(j_.alarmMinute+60)%1440;
    if(key==8)j_.alarmMinute=(j_.alarmMinute+1)%1440;
   }
  }
  return true;
 }
};
}
