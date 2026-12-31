#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include "ui/fault_policy.hpp"
#include "settings_list.hpp"
#include "settings_view.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace watchy;
int main(){
 State s{};s.nowEpochSeconds=1798559160;
 mite::Peripherals p{};mite2::Navigator nav(false);mite::Options o;o.utcOffsetSeconds=8*3600;
 auto render=[&](){hal::Frame f;watch_round::coverage().clear();auto r=mite_zh::render(s,false,p,nav,f,mite2::Gate::Interactive,o);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);return f;};
 nav.home(s,p);nav.dispatch(Button::Menu,s,p);for(unsigned i=0;i<3;++i)nav.dispatch(Button::Down,s,p);nav.dispatch(Button::Menu,s,p);assert(nav.state().page==mite::Page::Health);
 p.health.phase=mite::HealthPhase::Fault;p.health.signal=mite::Signal::Poor;p.health.manualStartAllowed=true;
 hal::Frame previous{};
 for(uint8_t i=1;i<=10;i++){
   p.health.diagnosticFault=i;p.health.stopRequired=i==10;
   p.health.bpm=0;p.health.spo2Pct=0;p.health.sampleFresh=false;p.health.ratioMilli=0;p.health.heartRateValid=p.health.spo2Valid=false;
   auto expected=render();if(i>1)assert(memcmp(previous.data,expected.data,sizeof previous.data));previous=expected;
   // Invalid previous values must never appear on failed display.
   p.health.bpm=199;p.health.spo2Pct=100;p.health.sampleFresh=true;p.health.ratioMilli=777;p.health.heartRateValid=p.health.spo2Valid=true;
   auto old=render();assert(!memcmp(old.data,expected.data,sizeof old.data));
 }
 p.health={};nav.home(s,p);nav.dispatch(Button::Menu,s,p);for(unsigned i=0;i<8&&nav.state().focus!=5;++i)nav.dispatch(Button::Down,s,p);nav.dispatch(Button::Menu,s,p);assert(nav.state().page==mite::Page::Storage);
 for(unsigned i=0;i<6;i++){p.storage.mount=mite::Mount(i);p.storage.checkAllowed=false;auto f=render();(void)f;}
 p.storage={};nav.home(s,p);nav.dispatch(Button::Menu,s,p);for(unsigned i=0;i<8&&nav.state().focus!=6;++i)nav.dispatch(Button::Down,s,p);nav.dispatch(Button::Menu,s,p);assert(nav.state().page==mite::Page::Steps);p.steps.phase=mite::StepsPhase::Fault;render();p.steps.stopRequired=true;render();
 lab::SettingsList list;lab::SettingsData data;data.caps.battery=true;list.press(8,data);list.press(8,data);list.press(1,data);assert(list.page()==lab::SettingsPage::Battery);
 for(unsigned i=0;i<=unsigned(faultui::Battery::ClockInvalid);i++){
   data.batteryReason=faultui::Battery(i);data.batteryKnown=i==unsigned(faultui::Battery::Estimated)||i==unsigned(faultui::Battery::Calibrated)||i==unsigned(faultui::Battery::Cached);
   data.batteryBars=0;hal::Frame frame;auto r=lab::renderSettingsList(list,data,frame);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
 }
 puts("PASS rendered battery all 15 reasons, Health 10 failure states, invalid value hiding, TF and steps states");
}
