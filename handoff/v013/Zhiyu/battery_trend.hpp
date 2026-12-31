#pragma once
#include "battery_log.hpp"
#include "battery_persist.hpp"
namespace lab { namespace battrend {
constexpr uint32_t Duration=900,DetachDeadline=120;
inline bool interval(unsigned m){return m==1||m==5||m==10||m==15;}
inline unsigned capacity(unsigned m){return interval(m)?Duration/(m*60)+1:0;}
struct Session {uint32_t epoch,last,nonce,nonce2,minutes,rows,budget,wakeWall,seq,checksum,offline;};
inline uint32_t seal(const Session&s){uint32_t h=0x54524e44u;for(uint32_t v:{s.epoch,s.last,s.nonce,s.nonce2,s.minutes,s.rows,s.budget,s.wakeWall,s.seq,s.offline})h=battery::mix(h,v);return h;}
inline bool valid(const Session&s){return battery::validEpoch(s.epoch)&&s.last>=s.epoch&&interval(s.minutes)&&s.rows<=capacity(s.minutes)&&s.budget<=Duration+60&&s.offline<=1&&s.checksum==seal(s);}
inline bool recover(Session&s,bool trusted,uint32_t seq,uint32_t wall){if(!trusted||!valid(s)||!s.offline||!seq||seq!=s.seq||wall<s.wakeWall||wall-s.wakeWall>90||s.budget>Duration)return false;s.budget+=60;s.checksum=seal(s);return true;}
// An ARM starts while a real local USB host is present. Any observed
// detach after that host, even before the stable-sampling window, is retained.
// A trusted deep resume already carries offline=1; boot USB false alone
// cannot create a new session or reset that evidence.
inline bool observeUsb(Session&s,bool connected){if(connected)return s.offline!=0;if(!s.offline){s.offline=1;s.checksum=seal(s);}return false;}
struct BeginControl {
 uint32_t generation=0,reason=0,epoch=0;bool offline=false,cancelled=false;
 void begin(uint32_t g){generation=g;reason=epoch=0;offline=cancelled=false;}
 void cancel(uint32_t g,unsigned why,uint32_t when){if(g!=generation||cancelled)return;cancelled=true;reason=why;epoch=when;}
 bool observe(uint32_t g,bool connected,unsigned usbReason,uint32_t when){if(g!=generation)return false;if(!connected)offline=true;else if(offline)cancel(g,usbReason,when);return cancelled;}
};
inline bool clockOK(uint32_t wall,uint32_t anchor,uint32_t elapsed){if(wall<anchor)return false;const uint32_t d=wall-anchor;return d>elapsed?d-elapsed<=5:elapsed-d<=5;}
inline bool expired(const Session&s,uint32_t wall,uint32_t awake){return !valid(s)||wall<s.epoch||wall<s.last||wall-s.epoch>=Duration||awake>=Duration||s.budget>=Duration-awake||(!s.rows&&(wall-s.epoch>=DetachDeadline||s.budget+awake>=DetachDeadline));}
inline bool due(const Session&s,uint32_t wall){return s.rows<capacity(s.minutes)&&(!s.rows||(wall>=s.last&&wall-s.last>=s.minutes*60));}
inline void meta(uint8_t*p,const Session&s){batpersist::put(p,s.epoch);batpersist::put(p+4,s.minutes);batpersist::put(p+8,Duration);batpersist::put(p+12,capacity(s.minutes));batpersist::put(p+16,s.nonce);batpersist::put(p+20,s.nonce2);}
inline unsigned get16(const uint8_t*p){return unsigned(p[0])|unsigned(p[1])<<8;}
inline bool validMeta(const uint8_t*p,uint32_t epoch){const unsigned m=batpersist::get(p+4);return batpersist::get(p)==epoch&&interval(m)&&batpersist::get(p+8)==Duration&&batpersist::get(p+12)==capacity(m);}
inline bool validRow(const uint8_t*p,uint32_t epoch,unsigned index,unsigned cap,uint32_t prev,unsigned intervalMin){const uint32_t t=batpersist::get(p),elapsed=batpersist::get(p+4);return t>=epoch&&elapsed==t-epoch&&elapsed<Duration&&(index==1||(elapsed>prev&&elapsed-prev>=intervalMin*60))&&get16(p+8)==index&&index<=cap;}
inline void put16(uint8_t*p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline unsigned quality(const batlog::Sample&s){if(s.rawMax>=4090&&s.rawMax<=4095)return 1;if(s.rawMin<=5&&(s.flags&batlog::RawValid))return 2;if(!(s.flags&batlog::RawValid))return 3;if(!(s.flags&batlog::MvValid)){if(s.mvMax>battery::AdcMaxMv)return 4;if(s.mvMin<battery::AdcMinMv)return 6;if(s.mvMax-s.mvMin>battery::MaxSpreadMv)return 7;return 8;}if(s.charge<0)return 5;return 0;}
inline void row(uint8_t*p,const Session&s,uint32_t epoch,const batlog::Sample&a,uint32_t awake,uint32_t deep,uint16_t owner,bool usb){
 memset(p,0,40);batpersist::put(p,epoch);batpersist::put(p+4,epoch-s.epoch);put16(p+8,uint16_t(s.rows+1));put16(p+10,a.rawMin);put16(p+12,a.rawMedian);put16(p+14,a.rawMax);put16(p+16,a.mvMin);put16(p+18,a.mvMedian);put16(p+20,a.mvMax);p[22]=a.flags;p[23]=uint8_t(a.charge);put16(p+24,(a.flags&batlog::Calibrated)&&!(a.flags&batlog::RailSuspect)?a.cellMv:0);batpersist::put(p+26,awake);batpersist::put(p+30,deep);put16(p+34,owner);p[36]=usb;p[37]=quality(a);
}
}}

