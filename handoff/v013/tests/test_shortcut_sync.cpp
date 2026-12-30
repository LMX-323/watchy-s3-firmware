#include "ancs_transport.hpp"
#include <cassert>
#include <string>
#include <vector>
#include <iostream>
#include <random>
using namespace watchy_ancs;
using namespace lab;
constexpr uint64_t now=1798596000;
struct Wire:Link{
 uint32_t epoch=0;std::vector<std::vector<uint8_t>> writes;
 bool discover(uint32_t e)override{epoch=e;return true;}
 bool write(uint32_t e,uint16_t,const uint8_t*b,size_t n)override{assert(e==epoch);writes.emplace_back(b,b+n);return true;}
 void close(uint32_t e)override{assert(e==epoch);}
};
void start(Session&s){Authorization a{};a.userEnabled=a.explicitlyBound=a.peerMatchesBoundIdentity=a.encrypted=a.authenticated=a.bonded=true;a.keyBytes=16;
 assert(s.begin(a,0));Handles h{3,4,20,21,10,11,30};s.discovered(s.epoch(),h,20);
 for(int i=0;i<3;i++)s.writeDone(s.epoch(),true,30+i);
 assert(s.state()==State::Ready);}
void event(Session&s,uint8_t u,uint8_t evt=0,uint8_t flags=0,uint64_t t=now){uint8_t b[]={evt,flags,4,1,u,0,0,0};s.incoming(s.epoch(),20,false,b,sizeof b,100,t);}
void attr(std::vector<uint8_t>&v,uint8_t a,const std::string&str){v.push_back(a);v.push_back(uint8_t(str.size()));v.push_back(uint8_t(str.size()>>8));v.insert(v.end(),str.begin(),str.end());}
std::vector<uint8_t> response(uint8_t u,uint8_t a,const std::string&str){std::vector<uint8_t>v={0,u,0,0,0};attr(v,a,str);return v;}
void feed(Session&s,const std::vector<uint8_t>&v,size_t b=0,size_t e=SIZE_MAX){for(size_t i=b;i<v.size()&&i<e;i++)s.incoming(s.epoch(),10,false,&v[i],1,120,now);}
void dispatch(Session&s,Wire&w,size_t size){auto n=w.writes.size();s.poll(100);assert(w.writes.size()==n+1&&w.writes.back().size()==size);s.writeDone(s.epoch(),true,110);}
void quiet(Session&s,Wire&w){auto n=w.writes.size();s.poll(130);assert(w.writes.size()==n);}
void app(Session&s,Wire&w,uint8_t uid,const char*name="com.apple.shortcuts"){event(s,uid);dispatch(s,w,6);feed(s,response(uid,0,name));}
void header(Session&s,Wire&w,uint8_t uid,const std::string&title,size_t size){dispatch(s,w,9);assert(w.writes.back()[5]==1&&w.writes.back()[8]==4);auto v=response(uid,1,title);attr(v,4,std::to_string(size));feed(s,v);}
void body(Session&s,Wire&w,uint8_t uid,const std::string&value){dispatch(s,w,8);assert(w.writes.back()[5]==3);feed(s,response(uid,3,value));}
bool parse(ShortcutKind kind,const std::string&v,ShortcutPacket&out,uint64_t stamp=now){return parseShortcut(kind,reinterpret_cast<const uint8_t*>(v.data()),v.size(),stamp,out);}
const std::string weather=R"({"temp":"291.07","feels":"290.1","hi":"293.02","lo":"288.18","hum":"49","rain":"10","uv":"0","wind":"1.54","code":"800","txt":"Mostly Sunny","wdir":"303","loc":"Synthetic City"})";
const std::string calendar=R"({"title":"Test Event","start_time":"2026-12-31T11:00:00+08:00","duration":"1:00:00","notes":"Synthetic","location":"Test Room","calName":"Home","id":1234567890})";
int main(){
 ShortcutPacket p{};assert(weather.size()>160&&parse(ShortcutKind::Weather,weather,p));
 assert(p.weather.celsius==18&&p.weather.sky==1&&p.weather.humidityDeci==490&&p.weather.rainDeci==100&&p.weather.windDeci==15&&p.weather.windDir==303);
 assert(parse(ShortcutKind::Weather,R"({"temp":"273.15","code":"01d"})",p)&&p.weather.celsius==0&&p.weather.sky==1);
 assert(parse(ShortcutKind::Weather,u8R"({"temp":"273.15","code":"","txt":"小雪"})",p)&&p.weather.sky==3);
 assert(parse(ShortcutKind::Weather,u8R"({"temp":"290.15","code":"","txt":"多云"})",p)&&p.weather.sky==2);
 assert(parse(ShortcutKind::Weather,u8R"({"temp":"291.07","txt":"不明状态"})",p)&&p.weather.sky==0&&p.weather.celsius==18);
 assert(!parse(ShortcutKind::Weather,R"({"temp":"20","code":"800"})",p)); // Celsius presented as Kelvin
 assert(!parse(ShortcutKind::Weather,R"({"temp":"291.07","temp":"273.15","code":800})",p));
 assert(!parse(ShortcutKind::Weather,R"({"temp":"291.07","rain":"101%","code":800})",p));
 assert(!parse(ShortcutKind::Weather,R"({"temp":"291.07","wind":"20 mph","code":800})",p));
 assert(!parse(ShortcutKind::Weather,R"({"temp":"99999999999999","code":800})",p));
 assert(!parse(ShortcutKind::Weather,R"({"temp":"291.07","code":800)",p));
 assert(!parse(ShortcutKind::Weather,R"X({"temp":"291.07","code":800} trailing)X",p));
 assert(!parse(ShortcutKind::Weather,weather,p,0));
 assert(parse(ShortcutKind::Calendar,calendar,p)&&p.calendar.durationSec==3600);
 uint64_t t=0,t2=0;assert(isoUtc("2026-12-31T11:00:00+08:00",t)&&isoUtc("2026-12-31T03:00:00Z",t2)&&t==t2);
 assert(!isoUtc("2026-02-29T11:00:00+08:00",t2)&&!isoUtc("2026-12-31T11:00:00",t2));
 assert(parse(ShortcutKind::Location,R"({"lat":"39.123456789","lon":"117.123456789","city":"Synthetic"})",p)&&p.location.latitudeE6==39123457);
 assert(!parse(ShortcutKind::Location,R"({"lat":"91","lon":"117"})",p));
 assert(!parse(ShortcutKind::Location,R"({"lat":"39","lon":"181"})",p));
 assert(!parse(ShortcutKind::Location,R"({"lat":"39","lon":"117","city":"\u0000"})",p));
 assert(parse(ShortcutKind::Location,R"({"lat":"39","lon":"117","city":"\u5929\u6d25"})",p)&&std::string(p.location.city)==u8"天津");
 WeatherCache cache;ShortcutStore store;
 assert(parse(ShortcutKind::Weather,weather,p)&&store.put(p,now,cache)&&cache.get(now).celsius==18);
 assert(parse(ShortcutKind::Weather,R"({"temp":"293.15","txt":"unknown"})",p,now+1)&&store.put(p,now+1,cache)&&store.weather(now+1)->sky==0&&cache.get(now+1).celsius==20&&cache.get(now+1).sky==0&&cache.valid(now+1));
 assert(store.weather(now+5400)&&!store.weather(now+5401));assert(parse(ShortcutKind::Weather,weather,p)&&!store.put(p,now+1,cache));
 assert(parse(ShortcutKind::Calendar,calendar,p)&&store.put(p,now,cache)&&store.calendarCount(now)==1);
 auto repeat=p;repeat.calendar.start+=86400;assert(store.put(repeat,now,cache)&&store.calendarCount(now)==2);assert(store.put(p,now,cache)&&store.calendarCount(now)==2);
 assert(parse(ShortcutKind::Location,R"({"lat":39,"lon":117})",p)&&store.put(p,now,cache)&&store.location(now));
 store.clearPrivate();assert(store.weather(now+1)&&!store.location(now+1)&&store.calendarCount(now+1)==0&&cache.get(now+1).celsius==20);
 store.clearWeather();assert(!store.weather(now+1)&&cache.valid(now+1));
 cache.clear();assert(!cache.valid(now+1));
 // Actual staged Session and bridge route; disabled and unrelated source never fetch body.
 Wire w;Session s(w);start(s);
 app(s,w,1);quiet(s,w);assert(!s.takeShortcut(p)&&s.inbox().count()==0);
 s.setShortcut(ShortcutWeatherPermission);app(s,w,2,"com.apple.shortcuts.fake");quiet(s,w);
 app(s,w,3);header(s,w,3,"Other Shortcut",weather.size());quiet(s,w);
 app(s,w,4);header(s,w,4,"BangleDumpWeather",shortcutBodyMax+1);quiet(s,w);
 app(s,w,5);header(s,w,5,"BangleDumpWeather",weather.size()+1);body(s,w,5,weather);assert(!s.takeShortcut(p));
 // Successful full body greater than ordinary 160B; independent preview OFF.
 app(s,w,6);header(s,w,6,"BangleDumpWeather",weather.size());body(s,w,6,weather);
 assert(s.takeShortcut(p)&&p.kind==ShortcutKind::Weather&&p.weather.celsius==18&&!s.takeShortcut(p)&&s.inbox().count()==0&&!s.takeAlert());
 // Default weather authorization cannot fetch private body even through
 // the exact trusted app and exact titles. Explicit permission is separate.
 std::string loc=R"({"lat":"39","lon":"117"})";
 app(s,w,7);header(s,w,7,"BangleDumpCalendar",calendar.size());quiet(s,w);assert(!s.takeShortcut(p));
 app(s,w,8);header(s,w,8,"BangleDumpLocation",loc.size());quiet(s,w);assert(!s.takeShortcut(p));
 s.setShortcut(ShortcutAllPermissions);
 app(s,w,17);header(s,w,17,"BangleDumpCalendar",calendar.size());body(s,w,17,calendar);assert(s.takeShortcut(p)&&p.kind==ShortcutKind::Calendar);
 app(s,w,18);header(s,w,18,"BangleDumpLocation",loc.size());body(s,w,18,loc);assert(s.takeShortcut(p)&&p.kind==ShortcutKind::Location);
 // Weather OFF with private still enabled must deny weather's body.
 s.setShortcut(ShortcutPrivatePermission);
 app(s,w,19);header(s,w,19,"BangleDumpWeather",weather.size());quiet(s,w);assert(!s.takeShortcut(p));
 app(s,w,20);header(s,w,20,"BangleDumpLocation",loc.size());body(s,w,20,loc);assert(s.takeShortcut(p)&&p.kind==ShortcutKind::Location);
 s.setShortcut(ShortcutWeatherPermission);
 app(s,w,21);header(s,w,21,"BangleDumpWeather",weather.size());body(s,w,21,weather);assert(s.takeShortcut(p)&&p.kind==ShortcutKind::Weather);
 // Permission generations preserve the other bit and never resurrect old frames.
 static_assert(shortcutKindAllowed(ShortcutWeatherPermission,ShortcutKind::Weather),"fresh boot weather only");
 static_assert(!shortcutKindAllowed(ShortcutWeatherPermission,ShortcutKind::Calendar)&&!shortcutKindAllowed(ShortcutWeatherPermission,ShortcutKind::Location),"no implicit private grant");
 static_assert(shortcutNextPermission(1,ShortcutPrivatePermission,true)==7,"new generation plus private");
 static_assert(shortcutNextPermission(7,ShortcutWeatherPermission,false)==10,"private preserved after weather off");
 static_assert(shortcutNextPermission(7,ShortcutPrivatePermission,false)==9,"host stop preserves weather enabled but clears private");
 static_assert(shortcutNextPermission(10,ShortcutPrivatePermission,false)==12,"host stop preserves weather disabled");
 static_assert(shortcutNextPermission(0xfffffffdu,ShortcutPrivatePermission,true)==3,"generation wrap");
 // Silent forbidden duplicate/old data, pre-existing and unauthenticated cases.
 event(s,9,0,4);quiet(s,w);event(s,9,1);dispatch(s,w,6);feed(s,response(9,0,"com.apple.shortcuts"));quiet(s,w);
 event(s,10,0,0,0);dispatch(s,w,6);feed(s,response(10,0,"com.apple.shortcuts"));quiet(s,w);
 // Disable/re-enable at every body fragment split cannot resurrect packet.
 for(size_t split=0;split<weather.size()+8;split++){
  Wire ww;Session q(ww);start(q);q.setShortcut(ShortcutAllPermissions);app(q,ww,11);header(q,ww,11,"BangleDumpWeather",weather.size());dispatch(q,ww,8);
  auto b=response(11,3,weather);feed(q,b,0,split);q.setShortcut(ShortcutPrivatePermission);q.setShortcut(ShortcutAllPermissions);feed(q,b,split);assert(!q.takeShortcut(p)&&q.state()==State::Ready);
 }
 // A new grant while a previously unapproved private header is already
 // in flight must not authorize that old UID. New source events only.
 {
  Wire ww;Session q(ww);start(q);q.setShortcut(ShortcutWeatherPermission);
  app(q,ww,26);dispatch(q,ww,9);auto head=response(26,1,"BangleDumpCalendar");attr(head,4,std::to_string(calendar.size()));
  feed(q,head,0,4);q.setShortcut(ShortcutAllPermissions);feed(q,head,4);
  quiet(q,ww);assert(!q.takeShortcut(p));
  app(q,ww,27);header(q,ww,27,"BangleDumpCalendar",calendar.size());
  q.setShortcut(ShortcutWeatherPermission);quiet(q,ww);assert(!q.takeShortcut(p)); // unsent body
  app(q,ww,28);header(q,ww,28,"BangleDumpWeather",weather.size());body(q,ww,28,weather);
  assert(q.takeShortcut(p)&&p.kind==ShortcutKind::Weather);
 }
 // Revoking private while weather remains enabled rejects every in-flight
 // calendar fragment, including quick re-enable. Subsequent weather is OK.
 for(size_t split=0;split<calendar.size()+8;split++){
  Wire ww;Session q(ww);start(q);q.setShortcut(ShortcutAllPermissions);
  app(q,ww,22);header(q,ww,22,"BangleDumpCalendar",calendar.size());dispatch(q,ww,8);
  auto b=response(22,3,calendar);feed(q,b,0,split);q.setShortcut(ShortcutWeatherPermission);q.setShortcut(ShortcutAllPermissions);
  feed(q,b,split);assert(!q.takeShortcut(p)&&q.state()==State::Ready);
  app(q,ww,23);header(q,ww,23,"BangleDumpWeather",weather.size());body(q,ww,23,weather);assert(q.takeShortcut(p)&&p.kind==ShortcutKind::Weather);
 }
 s.setPreview(true);app(s,w,12,"com.tencent.xin");dispatch(s,w,11);auto normal=response(12,1,"T");attr(normal,3,"M");feed(s,normal);assert(s.inbox().count()==1);
 // Wrong epoch after disconnect cannot join a fresh ANCS session.
 auto epoch=s.epoch();s.disconnected(epoch);assert(!s.takeShortcut(p)&&!s.inbox().count());start(s);s.setShortcut(ShortcutWeatherPermission);
 auto stale=response(6,3,weather);s.incoming(epoch,10,false,stale.data(),stale.size(),120,now);assert(!s.takeShortcut(p)&&s.state()==State::Ready);
 app(s,w,24);header(s,w,24,"BangleDumpLocation",loc.size());quiet(s,w);assert(!s.takeShortcut(p));
 app(s,w,25);header(s,w,25,"BangleDumpWeather",weather.size());body(s,w,25,weather);assert(s.takeShortcut(p)&&p.kind==ShortcutKind::Weather);
 // Fuzz all three parsers; no heap or persistent state.
 std::mt19937 rng(23);uint8_t random[200];
 for(int i=0;i<2000;i++){for(auto&b:random)b=uint8_t(rng());(void)parseShortcut(ShortcutKind(1+i%3),random,rng()%sizeof random,now,p);}
 static_assert(sizeof(watchy_bridge::Ancs)<=4096,"bounded expanded ANCS");
 static_assert(sizeof(watchy_bridge::Note)<=248,"ordinary note budget unchanged");
 std::cout<<"PASS shortcut routes, "<<(weather.size()+8)+(calendar.size()+8)<<" separate permission revoked-body splits, default weather only/private gate, rejoin, locale, dates/coordinates, source/size/stale, regular ANCS and fuzz; Ancs="<<sizeof(watchy_bridge::Ancs)<<" packet="<<sizeof(ShortcutPacket)<<" store="<<sizeof(ShortcutStore)<<"\n";
}
