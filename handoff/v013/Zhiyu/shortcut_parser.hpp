#ifndef WATCHY_V013_SHORTCUT_PARSER_HPP
#define WATCHY_V013_SHORTCUT_PARSER_HPP
#include "shortcut_data.hpp"
#include <cmath>
#include <cstring>
#include <cctype>
namespace lab {
constexpr size_t shortcutBodyMax=768;
inline ShortcutKind shortcutTitle(const uint8_t*p,size_t n){
 if(!p)return ShortcutKind::None;
 auto is=[&](const char*s){return n==strlen(s)&&!memcmp(p,s,n);};
 return is("BangleDumpWeather")?ShortcutKind::Weather:is("BangleDumpCalendar")?ShortcutKind::Calendar:
  is("BangleDumpLocation")?ShortcutKind::Location:ShortcutKind::None;
}
inline bool shortcutApp(const uint8_t*p,size_t n){
 static constexpr char app[]="com.apple.shortcuts";return p&&n==sizeof app-1&&!memcmp(p,app,n);
}
// Flat JSON only, fixed limits. Decode UTF-8 / JSON escapes without
// allocating or accepting malformed Unicode, NUL, or bidi control chars.
class ShortcutJson {
 const uint8_t*p_;size_t n_,i_=0;
 bool get(uint8_t&c){if(i_>=n_)return false;c=p_[i_++];return true;}
 static int hex(uint8_t x){return x>='0'&&x<='9'?x-'0':x>='a'&&x<='f'?x-'a'+10:x>='A'&&x<='F'?x-'A'+10:-1;}
 bool hex4(uint32_t&u){u=0;for(unsigned k=0;k<4;k++){uint8_t c;if(!get(c)||hex(c)<0)return false;u=(u<<4)|unsigned(hex(c));}return true;}
 static bool scalar(char*out,size_t cap,size_t&z,uint32_t c){
  if(!c||c>0x10ffff||(c>=0xd800&&c<=0xdfff)||(c>=0x202a&&c<=0x202e)||(c>=0x2066&&c<=0x2069))return false;
  if(c=='\n'||c=='\r'||c=='\t')c=' ';
  if(c<32||c==127)return false;
  unsigned k=c<0x80?1:c<0x800?2:c<0x10000?3:4;
  if(z+k>=cap)return false;
  if(k==1)out[z++]=char(c);
  else {
   if(k==2)out[z++]=char(0xc0|(c>>6));else if(k==3)out[z++]=char(0xe0|(c>>12));else out[z++]=char(0xf0|(c>>18));
   while(--k)out[z++]=char(0x80|((c>>(6*(k-1)))&63));
  }
  return true;
 }
public:
 ShortcutJson(const uint8_t*p,size_t n):p_(p),n_(n){}
 void ws(){while(i_<n_&&(p_[i_]==' '||p_[i_]=='\r'||p_[i_]=='\n'||p_[i_]=='\t'))++i_;}
 bool take(char c){ws();if(i_>=n_||p_[i_]!=uint8_t(c))return false;++i_;return true;}
 bool done(){ws();return i_==n_;}
 bool quoted(char*out,size_t cap){
  if(!take('"'))return false;
  size_t z=0;uint8_t c;
  while(get(c)){
   if(c=='"'){out[z]=0;return true;}
   uint32_t v=c;
   if(c=='\\'){
    if(!get(c))return false;
    if(c=='u'){
     if(!hex4(v))return false;
     if(v>=0xd800&&v<=0xdbff){uint8_t a,b;uint32_t lo;if(!get(a)||!get(b)||a!='\\'||b!='u'||!hex4(lo)||lo<0xdc00||lo>0xdfff)return false;v=0x10000+((v-0xd800)<<10)+(lo-0xdc00);}
    }else if(c=='"'||c=='\\'||c=='/')v=c;
    else if(c=='n'||c=='r'||c=='t')v=' ';else return false;
   }else if(c<32)return false;
   else if(c>=128){
    unsigned k=c>=0xc2&&c<=0xdf?1:c>=0xe0&&c<=0xef?2:c>=0xf0&&c<=0xf4?3:0;if(!k)return false;
    v=c&((1u<<(6-k))-1);
    const unsigned bytes=k;while(k--){if(!get(c)||(c&0xc0)!=0x80)return false;v=(v<<6)|(c&63);}
    if((bytes==1&&v<128)||(bytes==2&&v<2048)||(bytes==3&&v<65536))return false;
   }
   if(!scalar(out,cap,z,v))return false;
  }return false;
 }
 bool value(char*out,size_t cap){
  ws();if(i_>=n_)return false;if(p_[i_]=='"')return quoted(out,cap);
  // Strict JSON numbers; no exponent/NaN/infinity and no nested JSON.
  size_t z=0;while(i_<n_&&(p_[i_]=='-'||p_[i_]=='.'||(p_[i_]>='0'&&p_[i_]<='9'))){if(z+1>=cap)return false;out[z++]=char(p_[i_++]);}
  out[z]=0;
  size_t first=(out[0]=='-');if(z<=first||out[first]<'0'||out[first]>'9')return false;
  if(out[first]=='0'&&z>first+1&&out[first+1]!='.')return false;
  bool dot=false;for(size_t k=first;k<z;k++)if(out[k]=='.'){if(dot||k+1==z)return false;dot=true;}else if(out[k]<'0'||out[k]>'9')return false;
  return true;
 }
};
inline bool shortcutNumber(const char*s,double&v,const char*suffix=""){
 if(!s)return false;
 bool neg=*s=='-';if(neg)++s;
 if(*s<'0'||*s>'9')return false;
 unsigned digits=0;v=0;
 while(*s>='0'&&*s<='9'){if(++digits>9)return false;v=v*10+(*s++-'0');}
 if(*s=='.'){
  ++s;if(*s<'0'||*s>'9')return false;
  double f=.1;unsigned d=0;while(*s>='0'&&*s<='9'){if(++d>15)return false;v+=(*s++-'0')*f;f*=.1;}
 }
 if(*s&&strcmp(s,suffix))return false;
 if(neg)v=-v;
 return std::isfinite(v);
}
inline bool decimalRange(const char*s,double lo,double hi,double&v,const char*suffix=""){return shortcutNumber(s,v,suffix)&&v>=lo&&v<=hi;}
inline bool kelvin(const char*s,int16_t&deci){double n;if(!decimalRange(s,183.15,333.15,n))return false;deci=int16_t(std::lround((n-273.15)*10));return true;}
inline void shortText(char*out,size_t max,const char*s){
 size_t n=strlen(s);if(n>=max){n=max-1;while(n&&(uint8_t(s[n])&0xc0)==0x80)--n;}
 memcpy(out,s,n);out[n]=0;
}
inline uint8_t shortcutSky(const char*code,const char*txt){
 if(code&&*code){
  if(strlen(code)==3&&(code[2]=='d'||code[2]=='n')){
   if(!memcmp(code,"01",2))return 1;
   if(!memcmp(code,"02",2)||!memcmp(code,"03",2)||!memcmp(code,"04",2)||!memcmp(code,"50",2))return 2;
   if(!memcmp(code,"09",2)||!memcmp(code,"10",2)||!memcmp(code,"11",2)||!memcmp(code,"13",2))return 3;
  }
  double q;if(shortcutNumber(code,q)&&q==int(q)&&q>=200&&q<=804){
   int x=int(q);if(x==800)return 1;if(x>=801&&x<=804)return 2;
   if((x>=200&&x<=232)||(x>=300&&x<=321)||(x>=500&&x<=531)||(x>=600&&x<=622))return 3;
   if(x==701||x==711||x==721||x==731||x==741||x==751||x==761||x==762||x==771||x==781)return 2;
  }
 }
 // Locale fallback for a shortcut whose own English keyword mapping was
 // empty (e.g. Chinese iOS). Never guess a condition from temperature.
 char a[96]{};shortText(a,sizeof a,txt?txt:"");for(char& ch:a)if(ch>='A'&&ch<='Z')ch=char(ch+'a'-'A');
 auto has=[&](const char*s){return strstr(a,s)!=nullptr;};
 if(has("rain")||has("storm")||has("shower")||has("drizz")||has("snow")||has("flurr")||has("sleet")||has("hail")||has("雨")||has("雪")||has("冰雹")||has("雷"))return 3;
 if(has("cloud")||has("fog")||has("mist")||has("haze")||has("partly")||has("mostly sunny")||has("wind")||has("多云")||has("阴")||has("雾")||has("霾")||has("局部")||has("有风"))return 2;
 if(has("sunny")||has("clear")||has("晴"))return 1;
 return 0;
}
inline bool parseWeather(const uint8_t*b,size_t n,uint64_t stamp,ShortcutWeather&out){
 ShortcutWeather w{};ShortcutJson j(b,n);uint32_t seen=0;char code[20]{},text[96]{};
 if(!j.take('{'))return false;
 do{
  char key[32],val[256];if(!j.quoted(key,sizeof key)||!j.take(':')||!j.value(val,sizeof val))return false;
  const char* keys[]={"temp","feels","hi","lo","hum","rain","uv","wind","wdir","code","txt","loc"};
  int k=0;while(k<12&&strcmp(keys[k],key))++k;
  if(k==12||(seen&(1u<<k)))return false;
  seen|=1u<<k;double f=0;
  switch(k){
   case 0:if(!decimalRange(val,183.15,333.15,f))return false;w.celsius=int8_t(std::lround(f-273.15));break;
   case 1:if(!*val)break;if(!kelvin(val,w.feelsDeci))return false;w.fields|=Feels;break;
   case 2:if(!*val)break;if(!kelvin(val,w.hiDeci))return false;w.fields|=High;break;
   case 3:if(!*val)break;if(!kelvin(val,w.loDeci))return false;w.fields|=Low;break;
   case 4:if(!*val)break;if(!decimalRange(val,0,100,f,"%"))return false;w.humidityDeci=uint16_t(std::lround(f*10));w.fields|=Humidity;break;
   case 5:if(!*val)break;if(!decimalRange(val,0,100,f,"%"))return false;w.rainDeci=uint16_t(std::lround(f*10));w.fields|=Rain;break;
   case 6:if(!*val)break;if(!decimalRange(val,0,50,f))return false;w.uvDeci=uint16_t(std::lround(f*10));w.fields|=Uv;break;
   case 7:if(!*val)break;if(!decimalRange(val,0,400,f))return false;w.windDeci=uint16_t(std::lround(f*10));w.fields|=Wind;break;
   case 8:if(!*val)break;if(decimalRange(val,0,360,f,"°")){w.windDir=uint16_t(std::lround(f));w.fields|=WindDirection;}else {
     const char* dirs[]={"N","NNE","NE","ENE","E","ESE","SE","SSE","S","SSW","SW","WSW","W","WNW","NW","NNW"};
     bool ok=false;for(unsigned i=0;i<16;i++)if(!strcmp(val,dirs[i])){w.windDir=uint16_t(std::lround(i*22.5));w.fields|=WindDirection;ok=true;break;}
     if(!ok){
      const char* cn[]={"北","北东北","东北","东东北","东","东东南","东南","南东南","南","南西南","西南","西西南","西","西西北","西北","北西北"};
      for(unsigned i=0;i<16;i++){
       const size_t k=strlen(cn[i]);
       if(!strncmp(val,cn[i],k)&&(!val[k]||!strcmp(val+k,"风"))){w.windDir=uint16_t(std::lround(i*22.5));w.fields|=WindDirection;ok=true;break;}
      }
      // Unknown textual compass direction is optional; reject invalid
      // numeric direction rather than silently clipping it.
      if(!ok&&(*val=='-'||(*val>='0'&&*val<='9')))return false;
     }
    }break;
   case 9:if(strlen(val)>=sizeof code)return false;strcpy(code,val);break;
   case 10:shortText(text,sizeof text,val);shortText(w.condition,sizeof w.condition,val);if(*val)w.fields|=Condition;break;
   case 11:shortText(w.city,sizeof w.city,val);if(*val)w.fields|=City;break;
  }
 }while(j.take(','));
 if(!j.take('}')||!j.done()||!(seen&1)||!WeatherCache::timed(stamp,stamp))return false;
 w.sky=shortcutSky(code,text); // 0 is valid temperature-only, never a guessed sky
 if((w.fields&(High|Low))==(High|Low)&&w.loDeci>w.hiDeci)return false;
 w.stamp=stamp;out=w;return true;
}

inline bool parseLocation(const uint8_t*b,size_t n,uint64_t stamp,ShortcutLocation&out){
 ShortcutLocation v{};ShortcutJson j(b,n);unsigned seen=0;
 if(!j.take('{'))return false;
 do{char key[16],val[256];if(!j.quoted(key,sizeof key)||!j.take(':')||!j.value(val,sizeof val))return false;
  unsigned bit=!strcmp(key,"lat")?1:!strcmp(key,"lon")?2:!strcmp(key,"city")?4:0;double x;
  if(!bit||(seen&bit))return false;
  seen|=bit;
  if(bit==1){if(!decimalRange(val,-90,90,x))return false;v.latitudeE6=int32_t(std::lround(x*1e6));}
  else if(bit==2){if(!decimalRange(val,-180,180,x))return false;v.longitudeE6=int32_t(std::lround(x*1e6));}
  else shortText(v.city,sizeof v.city,val);
 }while(j.take(','));
 if(!j.take('}')||!j.done()||(seen&3)!=3||!WeatherCache::timed(stamp,stamp))return false;
 v.stamp=stamp;out=v;return true;
}
inline bool timeDigits(const char*&p,unsigned n,int&v){v=0;while(n--){if(*p<'0'||*p>'9')return false;v=v*10+(*p++-'0');}return true;}
inline bool timeChar(const char*&p,char c){if(*p!=c)return false;++p;return true;}
inline bool isoUtc(const char*p,uint64_t&epoch){
 int y,m,d,h,mi,se;
 if(!timeDigits(p,4,y)||!timeChar(p,'-')||!timeDigits(p,2,m)||!timeChar(p,'-')||!timeDigits(p,2,d)||
   !timeChar(p,'T')||!timeDigits(p,2,h)||!timeChar(p,':')||!timeDigits(p,2,mi)||!timeChar(p,':')||!timeDigits(p,2,se))return false;
 const auto leap=[](int a){return a%4==0&&(a%100!=0||a%400==0);};
 const int md[]={31,28+(leap(y)?1:0),31,30,31,30,31,31,30,31,30,31};
 if(y<2020||y>2099||m<1||m>12||d<1||d>md[m-1]||h>23||mi>59||se>59)return false;
 if(*p=='.'){++p;unsigned k=0;while(*p>='0'&&*p<='9'){if(++k>9)return false;++p;}if(!k)return false;}
 int off=0;
 if(*p=='Z')++p;
 else{int a,b;const char sign=*p;if(sign!='+'&&sign!='-')return false;++p;
   if(!timeDigits(p,2,a)||!timeChar(p,':')||!timeDigits(p,2,b)||a>14||b>59||(a==14&&b))return false;
   off=(a*60+b)*(sign=='-'?-1:1);
 }
 if(*p)return false;
 uint64_t days=0;for(int yy=1970;yy<y;++yy)days+=365+leap(yy);
 for(int mm=1;mm<m;++mm)days+=md[mm-1];
 days+=d-1;
 const int64_t t=int64_t(days*86400ull)+h*3600+mi*60+se-off*60;
 if(t<1577836800ll||t>=4102444800ll)return false;
 epoch=uint64_t(t);return true;
}
inline bool duration(const char*p,uint32_t&out){
 if(!*p){out=0;return true;}
 unsigned h=0,n=0;while(*p>='0'&&*p<='9'){if(++n>3)return false;h=h*10+unsigned(*p++-'0');}
 int m,s;if(!n||h>744||!timeChar(p,':')||!timeDigits(p,2,m)||!timeChar(p,':')||!timeDigits(p,2,s)||*p||m>59||s>59)return false;
 out=h*3600u+unsigned(m)*60u+unsigned(s);
 return out<=31u*86400u;
}
inline bool parseCalendar(const uint8_t*b,size_t n,uint64_t stamp,ShortcutCalendar&out){
 ShortcutCalendar v{};ShortcutJson j(b,n);unsigned seen=0;
 if(!j.take('{'))return false;
 do{char key[24],val[256];if(!j.quoted(key,sizeof key)||!j.take(':')||!j.value(val,sizeof val))return false;
  const char* keys[]={"id","title","start_time","duration","notes","location","calName"};
  unsigned k=0;while(k<7&&strcmp(keys[k],key))++k;
  if(k==7||(seen&(1u<<k)))return false;
  seen|=1u<<k;
  switch(k){
   case 0:if(!*val||strlen(val)>=sizeof v.id)return false;for(const char*p=val;*p;++p)if(*p<'0'||*p>'9')return false;strcpy(v.id,val);break;
   case 1:shortText(v.title,sizeof v.title,val);break;
   case 2:if(!isoUtc(val,v.start))return false;break;
   case 3:if(!duration(val,v.durationSec))return false;break;
   case 4:shortText(v.notes,sizeof v.notes,val);break;
   case 5:shortText(v.location,sizeof v.location,val);break;
   case 6:shortText(v.calendar,sizeof v.calendar,val);break;
  }
 }while(j.take(','));
 if(!j.take('}')||!j.done()||(seen&7)!=7||!v.title[0]||!WeatherCache::timed(stamp,stamp)||v.start+v.durationSec<stamp||v.start>stamp+366u*86400u)return false;
 v.received=stamp;out=v;return true;
}
inline bool parseShortcut(ShortcutKind kind,const uint8_t*b,size_t n,uint64_t stamp,ShortcutPacket&out){
 if(!b||!n||n>shortcutBodyMax)return false;
 // Only a complete valid packet can cross into the UI thread.
 ShortcutPacket p{};p.kind=kind;
 bool ok=kind==ShortcutKind::Weather?parseWeather(b,n,stamp,p.weather):
  kind==ShortcutKind::Calendar?parseCalendar(b,n,stamp,p.calendar):
  kind==ShortcutKind::Location?parseLocation(b,n,stamp,p.location):false;
 if(!ok)return false;
 out=p;return true;
}
}

#endif // WATCHY_V013_SHORTCUT_PARSER_HPP
