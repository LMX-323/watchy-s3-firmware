"""Independent timing owner, staged after info/power/health overlays."""
from pathlib import Path
import shutil

def install(target):
    target=Path(target)
    for name in ('timing_runtime.hpp','timing_view.hpp'):
        shutil.copyfile(Path(__file__).with_name(name),target/name)

def patch_entry(path):
    path=Path(path)
    s=path.read_text(encoding='utf-8')
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('timing entry drift: '+a[:80])
        s=s.replace(a,b)
    edit('#include "info_view.hpp"','#include "info_view.hpp"\n#include "timing_view.hpp"')
    edit('SleepRuntime sleep;','''SleepRuntime sleep;
timing::Runtime timingOwner;
RTC_NOINIT_ATTR timing::Journal rtcTiming;
RTC_NOINIT_ATTR uint32_t rtcTimingSequence;
void restoreTiming(){
 const bool trusted=esp_reset_reason()==ESP_RST_DEEPSLEEP&&sleep.restored()&&sleep.timeValid()&&rtcTimingSequence==sleep.sleepSequence();
 timingOwner.restore(rtcTiming,trusted,sleep.epoch(),millis());rtcTiming.magic=0;rtcTimingSequence=0;
}
void timingBeforeSleep(uint32_t seq){
 timingOwner.tick(sleep.epoch(),millis());const auto j=timingOwner.journal();
 rtcTiming.magic=0;rtcTimingSequence=seq;rtcTiming=j;
}
bool timingAlertVisible(){
 const auto p=mite::displayPage(nav.state(),peripherals);
 return timingOwner.event()!=timing::Event::None&&(p==mite::Page::Timer||p==mite::Page::Home);
}''')
    edit('void powerBeforeSleep(uint32_t seq){','void powerBeforeSleep(uint32_t seq){\n timingBeforeSleep(seq);')
    edit('  healthInteraction=true;healthLastInteraction=millis();stopHealthBackground();','''  if(!patternMode&&timingAlertVisible()){
    // Acknowledge only after the alert reached glass; never conceal active safety views.
    if((mask==1||mask==2)&&!dirty&&!panel.busy()&&drawnRevision==completedRevision){
      timingOwner.acknowledge();forceFull=dirty=true;
    }
    return;
  }
  if(!patternMode&&mite::displayPage(nav.state(),peripherals)==mite::Page::Timer){
    timingOwner.tick(sleep.epoch(),millis());
    if(timingOwner.event()!=timing::Event::None){dirty=true;return;}
    if(timingOwner.press(mask,sleep.epoch(),8*3600)){dirty=true;return;}
  }
  healthInteraction=true;healthLastInteraction=millis();stopHealthBackground();''')
    edit('  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);','''  const auto pageBeforeTiming=nav.state().page;
  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);
  if(pageBeforeTiming!=mite::Page::Timer&&nav.state().page==mite::Page::Timer)timingOwner.enter();''')
    edit('  if(infoPage(page))return {D67ViewScope::App','''  if(timingAlertVisible())return {D67ViewScope::App,240,0};
  if(page==mite::Page::Timer)return {D67ViewScope::App,uint8_t(page),uint8_t(timingOwner.page())};
  if(infoPage(page))return {D67ViewScope::App''')
    edit('  const uint64_t epoch=sleep.epoch();','''  const uint64_t epoch=sleep.epoch();
  const auto timingOld=timingOwner.event();
  const auto timingCountdown=timingOwner.remaining()/5u,timingWatch=timingOwner.elapsed()/5u;
  timingOwner.tick(epoch,millis());
  if(!patternMode&&timingOld!=timingOwner.event()&&timingAlertVisible())dirty=true;
  if(!patternMode&&mite::displayPage(nav.state(),peripherals)==mite::Page::Timer&&
    ((timingOwner.page()==timing::Page::Countdown&&timingCountdown!=timingOwner.remaining()/5u)||
     (timingOwner.page()==timing::Page::Stopwatch&&timingWatch!=timingOwner.elapsed()/5u)))dirty=true;''')
    edit('if(grayEnabled && (patternMode ? patternId==4 : nav.state().page==mite::Page::Home))','if(grayEnabled && (patternMode ? patternId==4 : nav.state().page==mite::Page::Home&&!timingAlertVisible()))')
    edit('      else if(infoPage(mite::displayPage(nav.state(),peripherals)))','''      else if(timingAlertVisible()||mite::displayPage(nav.state(),peripherals)==mite::Page::Timer)
        r=renderTiming(timingOwner,timingAlertVisible(),sleep.timeValid(),frame);
      else if(infoPage(mite::displayPage(nav.state(),peripherals)))''')
    edit('    if(!renderFault&&!panel.fault()&&!dirty&&!pendingPartial&&completedRevision==drawnRevision && drawnRevision!=0){','''    if(!renderFault&&!panel.fault()&&!dirty&&!pendingPartial&&completedRevision==drawnRevision && drawnRevision!=0){
#if defined(WATCHY_TIMING_MOTOR_VERIFIED) && WATCHY_TIMING_MOTOR_VERIFIED == 1
      // Seller pin map and bundled firmware indicate IO17 active-high. This opt-in
      // still requires the actual modified board's motor driver/polarity and
      // off-state verification. No drive occurs in the normal build.
      if(timingAlertVisible()&&timingOwner.notificationPending()&&
         !panel.busy()&&state.batteryBarsKnown&&state.batteryBars>0&&
         !healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&!weatherBusy()&&
         !mite::audioBusy(peripherals.audio)&&!peripherals.audio.captureActive&&!peripherals.audio.playbackActive&&
         !patternMode&&panel.displayedView().page==240&&digitalRead(7)&&digitalRead(6)&&digitalRead(0)&&digitalRead(45)){
        timingOwner.markNotification();
        // Exactly one bounded pulse; synchronous off before any sleep or normal
        // return. No new wake source, repeated pulse, or shared audio ownership.
        digitalWrite(17,LOW);pinMode(17,OUTPUT);
        const int64_t motorDeadline=esp_timer_get_time()+80000;
        digitalWrite(17,HIGH);
        while(esp_timer_get_time()<motorDeadline&&digitalRead(7)&&digitalRead(6)&&digitalRead(0)&&digitalRead(45))delay(1);
        digitalWrite(17,LOW);
      }
#endif''')
    edit('  lab::sleep.begin();','  lab::sleep.begin();\n  lab::restoreTiming();')
    path.write_text(s,encoding='utf-8')
