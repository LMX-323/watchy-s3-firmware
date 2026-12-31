#ifndef WATCHY_V013_WEATHER_CACHE_HPP
#define WATCHY_V013_WEATHER_CACHE_HPP
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace lab {
struct WeatherReading {uint8_t sky=0;int8_t celsius=0;};
constexpr uint64_t weatherTtl=5400;
inline bool weatherValues(int sky,int t){return sky>=0&&sky<=3&&t>=-90&&t<=60;}
// Historical provider decoder, retained for source-only regression; not a runtime source.
inline bool weatherCode(int code,int temp,WeatherReading &out){
 if(code<113||code>395||temp<-90||temp>60)return false;
 out.sky=uint8_t(code==113?1:(code<176||code==248||code==260)?2:3);
 out.celsius=int8_t(temp);return true;
}
// Weather consent is distinct from private data and the summary. Only the
// pre-existing trusted reset/window guard authorizes restore; cold defaults ON.
struct WeatherConsentJournal {uint32_t magic;uint32_t flags;uint32_t complement;};
constexpr uint32_t weatherConsentMagic=0x49504332;
inline WeatherConsentJournal encodeWeatherConsent(bool on){const uint32_t f=on?1u:0u;return {weatherConsentMagic,f,~f};}
inline bool decodeWeatherConsent(const WeatherConsentJournal&j,bool trusted){return !trusted||j.magic!=weatherConsentMagic||j.flags>1||j.complement!=~j.flags?true:j.flags!=0;}
struct WeatherJournal {uint32_t magic=0,crc=0;uint64_t stamp=0;uint8_t sky=0;int8_t celsius=0;};
inline uint32_t weatherCrc(const WeatherJournal&j){
 uint32_t c=0xffffffffu;
 auto add=[&](uint8_t b){c^=b;for(unsigned n=0;n<8;++n)c=(c>>1)^((c&1)?0xedb88320:0);};
 for(unsigned i=0;i<8;++i)add(uint8_t(j.stamp>>(8*i)));
 add(j.sky);add(uint8_t(j.celsius));return ~c;
}
class WeatherCache {
 WeatherJournal j_{};
 static constexpr uint32_t magic=0x49505732;
public:
 static bool timed(uint64_t stamp,uint64_t now){return now>=1577836800ull&&now<4102444800ull&&stamp>=1577836800ull&&stamp<=now&&now-stamp<weatherTtl;}
 bool valid(uint64_t now)const{return j_.magic==magic&&j_.crc==weatherCrc(j_)&&weatherValues(j_.sky,j_.celsius)&&timed(j_.stamp,now);}
 WeatherReading get(uint64_t now)const{WeatherReading v{};if(valid(now)){v.sky=j_.sky;v.celsius=j_.celsius;}return v;}
 const WeatherJournal& journal()const{return j_;}
 void restore(const WeatherJournal& j,bool trusted,uint64_t now){j_={};if(trusted){j_=j;if(!valid(now))j_={};}}
 bool put(uint64_t stamp,uint64_t now,WeatherReading v){
  if(!timed(stamp,now)||!weatherValues(v.sky,v.celsius)||(valid(now)&&stamp<j_.stamp))return false;
  j_.magic=magic;j_.stamp=stamp;j_.sky=v.sky;j_.celsius=v.celsius;j_.crc=weatherCrc(j_);return true;
 }
 void clear(){j_={};}
 void invalidate(uint64_t now){if(!valid(now))j_={};}
};

// Historical static JSON decoder helper; never routes data into the firmware.
inline bool weatherInt(const char *&s,int &v,unsigned maxDigits,bool signedValue=false){
 bool neg=false;if(signedValue&&(*s=='-'||*s=='+')){neg=*s=='-';++s;}
 unsigned n=0,value=0;
 while(*s>='0'&&*s<='9'&&n<maxDigits){value=value*10+unsigned(*s++-'0');++n;}
 if(!n||(*s>='0'&&*s<='9'))return false;
 v=neg?-int(value):int(value);return true;
}

}

#endif // WATCHY_V013_WEATHER_CACHE_HPP
