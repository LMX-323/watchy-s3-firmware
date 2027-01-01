#pragma once
#include <stdint.h>
#include <stddef.h>
namespace lab {
// Native Bluetooth SIG Current Time Service. No interpretation of ANCS dates.
struct PhoneTimeSample { uint64_t utc; uint32_t ms; constexpr PhoneTimeSample(uint64_t t=0,uint32_t m=0):utc(t),ms(m){} };
inline bool phoneTimeValid(uint64_t utc){return utc>=1735689600ull&&utc<4102444800ull;}
inline bool ctsOffset(const uint8_t* p,size_t n,int& minutes){
 if(!p||n!=2)return false;
 int zone=p[0]<128?int(p[0]):int(p[0])-256;
 if(zone< -48||zone>56 || (p[1]!=0&&p[1]!=2&&p[1]!=4&&p[1]!=8))return false;
 minutes=(zone+int(p[1]))*15;return minutes>=-720&&minutes<=840;
}
inline bool ctsUtc(const uint8_t* p,size_t n,int offsetMinutes,uint64_t& utc){
 if(!p||n!=10||offsetMinutes< -720||offsetMinutes>840)return false;
 const unsigned y=unsigned(p[0])+(unsigned(p[1])<<8),m=p[2],d=p[3],h=p[4],mi=p[5],se=p[6],dow=p[7];
 auto leap=[](unsigned v){return v%4==0&&(v%100!=0||v%400==0);};
 if(y<2024||y>2100||m<1||m>12||h>23||mi>59||se>59||dow>7)return false;
 const unsigned md[]={31u,28u+unsigned(leap(y)),31u,30u,31u,30u,31u,31u,30u,31u,30u,31u};
 if(d<1||d>md[m-1])return false;
 uint64_t days=0;for(unsigned a=1970;a<y;a++)days+=365+unsigned(leap(a));
 for(unsigned a=1;a<m;a++)days+=md[a-1];days+=d-1;
 if(dow && dow!=unsigned((days+3)%7+1))return false; // 1970-01-01 Thursday
 const int64_t t=int64_t(days*86400ull)+h*3600+mi*60+se-offsetMinutes*60;
 if(t<0||!phoneTimeValid(uint64_t(t)))return false;
 utc=uint64_t(t);return true;
}
enum class PhoneCorrection:uint8_t {Reject,AlreadyClose,Set};
inline PhoneCorrection phoneCorrection(PhoneTimeSample s,uint32_t now,uint64_t existing,bool allowed,uint64_t& out){
 const uint32_t age=now-s.ms; // wrap-safe monotonic counter, maximum 5 seconds
 if(!allowed||!phoneTimeValid(s.utc)||age>5000)return PhoneCorrection::Reject;
 const auto t=s.utc+age/1000;
 if(!phoneTimeValid(t))return PhoneCorrection::Reject;
 if(phoneTimeValid(existing)){
  const auto diff=t>existing?t-existing:existing-t;
  if(diff<=1)return PhoneCorrection::AlreadyClose;
  if(diff>86400)return PhoneCorrection::Reject; // larger trusted-clock jumps need explicit USB service
 }
 out=t;return PhoneCorrection::Set;
}
}
