#include "../Zhiyu/settings_view.hpp"
#include <cassert>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <string>
using namespace lab;
using P=SettingsPage;using I=SettingsIntent;
using watchy::hal::Frame;
static unsigned frames=0;
static void draw(const SettingsList& list,const SettingsData& data,const std::string& dir="",const char* name=nullptr){
 Frame f;const auto r=renderSettingsList(list,data,f);if(!r.rendered)
  std::fprintf(stderr,"settings list page %u focus %u: clip=%u missing=%u forbidden=%u\n",unsigned(list.page()),unsigned(list.focus(settingsRows(list.page(),data))),unsigned(r.clippedPixels),unsigned(r.missingStaticGlyphs),unsigned(r.forbiddenCalls));
 assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
 ++frames;
 if(name&&!dir.empty()){
  std::ofstream o(dir+"/"+name+".pbm",std::ios::binary);assert(o.good());
  o<<"P4\n200 200\n";o.write(reinterpret_cast<const char*>(f.data),sizeof f.data);
 }
}
static void go(SettingsList& l,const SettingsData& d,unsigned index){
 l.reset();
 for(unsigned i=0;i<index;++i)assert(l.press(8,d)==I::None);
 assert(l.press(1,d)==I::None);
}
int main(int argc,char**argv){
 const std::string dir=argc==2?argv[1]:"";
 assert(!settingsKeyAllowed(1,true,false,3,3)&&!settingsKeyAllowed(1,false,true,3,3));
 assert(!settingsKeyAllowed(1,false,false,0,0)&&!settingsKeyAllowed(1,false,false,4,3));
 assert(settingsKeyAllowed(1,false,false,3,3)&&settingsKeyAllowed(4,true,true,4,3)&&settingsKeyAllowed(2,true,true,4,3));
 SettingsData d;SettingsList l;assert(settingsRows(P::Root,d).count==2);
 { Frame f;auto r=renderSettingsList(l,d,f);assert(r.rendered);
   assert(f.ink(9,73)&&f.ink(190,90)&&!f.ink(9,99)&&!f.ink(9,115)); }
 draw(l,d,dir,"01-root");assert(l.press(4,d)==I::None&&l.focus(settingsRows(l.page(),d))==0);
 assert(l.press(1,d)==I::None&&l.page()==P::Computer);
 assert(l.press(1,d)==I::None); // USB status is read-only
 d.usb=d.timeValid=d.rtc=d.sleepKnown=true;d.wake="keys";
 draw(l,d,dir,"02-computer");
 assert(l.press(8,d)==I::None&&l.press(8,d)==I::None);
 assert(l.press(1,d)==I::SleepToggle);d.sleepEnabled=true;draw(l,d,dir,"03-sleep");
 l.press(8,d);l.press(8,d);assert(l.press(1,d)==I::Hold);
 assert(l.first(settingsRows(l.page(),d))==1);draw(l,d,dir,"04-hold");
 assert(l.press(2,d)==I::None&&l.page()==P::Root&&l.focus(settingsRows(l.page(),d))==0);
 l.press(8,d);assert(l.press(1,d)==I::None&&l.page()==P::Display);
 assert(l.press(1,d)==I::FaceToggle);d.pref.round=true;draw(l,d,dir,"05-face");
 l.press(8,d);assert(l.press(1,d)==I::GrayToggle);d.pref.gray=true;
 l.press(8,d);assert(l.press(1,d)==I::PartialToggle);d.pref.partial=true;draw(l,d,dir,"06-display");
 l.press(8,d);assert(l.press(1,d)==I::None); // experimental note not itself a toggle
 assert(l.press(2,d)==I::None&&l.focus(settingsRows(P::Root,d))==1);
 assert(l.press(2,d)==I::Exit);
 // All display preference states preserve visible paused/active semantics.
 for(unsigned bits=0;bits<8;++bits){
  d.pref.round=bits&1;d.pref.gray=bits&2;d.pref.partial=bits&4;go(l,d,1);
  for(unsigned i=0;i<4;++i){draw(l,d);l.press(8,d);}
 }
 // Every capability combination must match actual enabled entries.
 for(unsigned bits=0;bits<8;++bits){
  d.caps.bluetooth=bits&1;d.caps.wifi=bits&2;d.caps.battery=bits&4;l.reset();
  auto rows=settingsRows(P::Root,d);assert(rows.count==2+unsigned(d.caps.bluetooth)+unsigned(d.caps.wifi)+unsigned(d.caps.battery));
  for(unsigned i=0;i<rows.count;++i){assert(l.focus(rows)==i);draw(l,d);l.press(8,d);}
  assert(l.focus(rows)==rows.count-1); // bounded no wrap
 }
 d.caps.bluetooth=d.caps.wifi=d.caps.battery=true;
 l.reset();for(int i=0;i<4;++i)l.press(8,d);draw(l,d,dir,"07-more");
 assert(l.first(settingsRows(P::Root,d))==1);assert(l.press(1,d)==I::None&&l.page()==P::Battery);
 d.batteryKnown=true;d.batteryBars=2;draw(l,d,dir,"08-battery");
 assert(l.press(2,d)==I::None&&l.focus(settingsRows(P::Root,d))==4);
 go(l,d,2);assert(l.page()==P::Bluetooth&&l.press(1,d)==I::BleToggle);
 d.bleEnabled=true;draw(l,d,dir,"09-bluetooth");l.press(8,d);assert(l.press(1,d)==I::BlePreview);
 d.blePreview=true;l.press(8,d);assert(l.press(1,d)==I::BleForget);
#ifdef WATCHY_SHORTCUT_SYNC
 d.caps.shortcuts=true;assert(d.weatherSyncEnabled&&!d.privateSyncEnabled);
 l.press(8,d);draw(l,d);assert(l.press(1,d)==I::WeatherSyncToggle);d.weatherSyncEnabled=false;draw(l,d);
 l.press(8,d);draw(l,d);assert(l.press(1,d)==I::PrivateSyncToggle);d.privateSyncEnabled=true;draw(l,d);
#endif
 d.bleChallenge=true;d.bleNumber=123456;draw(l,d,dir,"10-pairing");
 l.press(4,d);draw(l,d,dir,"11-confirm");assert(l.press(1,d)==I::BleConfirm);
 l.press(8,d);assert(l.press(1,d)==I::BleCancel);
 assert(l.press(2,d)==I::BleCancel&&l.page()==P::Root); // challenge back stops pairing
 d.bleChallenge=false;go(l,d,3);assert(l.page()==P::Wifi&&l.press(1,d)==I::WifiToggle);
 d.wifiKnown=true;d.wifiProvision=true;draw(l,d,dir,"12-wifi");
 l.press(8,d);assert(l.press(1,d)==I::None);d.wifiProvision=false;d.wifiConnected=true;draw(l,d);
 d.wifiConnected=false;d.wifiError=true;draw(l,d);
 // All maintenance observation combinations including unknown time/prefs.
 for(unsigned bits=0;bits<32;++bits){
  d.usb=bits&1;d.timeValid=bits&2;d.sleepKnown=bits&4;d.sleepEnabled=bits&8;d.held=bits&16;
  for(bool rtc:{false,true})for(const auto*wake:{"reset","timer","keys"}){
   d.rtc=rtc;d.wake=wake;go(l,d,0);
   for(unsigned i=0;i<5;++i){draw(l,d);l.press(8,d);}
  }
 }
 printf("PASS settings list navigation, read-only/action isolation, optional capabilities, bounded scrolling, back restoration, pairing actions, original display/maintenance values; %u render frames.\n",frames);
}
