#include "ui/mite_theme_zh/adapter.hpp"
#include <sys/time.h>
#include <esp_timer.h>
#include <esp_ota_ops.h>
#include <SPI.h>
#include "d67_panel.hpp"
#include "sleep_runtime.hpp"
#include "maintenance_view.hpp"
#include "battery_runtime.hpp"
#ifdef WATCHY_D67_FACE_D
#include "ui/mite_theme_stockface/coverage.hpp"
#endif

#if !CONFIG_IDF_TARGET_ESP32S3 || defined(BOARD_HAS_PSRAM) || CONFIG_SPIRAM_BOOT_INIT || !ARDUINO_USB_MODE || !ARDUINO_USB_CDC_ON_BOOT
#error Incorrect board configuration
#endif
// Preserve the original application's storage: never let Arduino auto-format factory NVS.
extern "C" esp_err_t __wrap_nvs_flash_init(){ return ESP_ERR_NOT_SUPPORTED; }

namespace lab {
using namespace watchy;
State state{};
mite2::Navigator nav;
mite::Peripherals peripherals;  // no physical peripheral authorizations in v0.13
hal::Frame frame;
D67Panel panel;
SleepRuntime sleep;
battery::Runtime batteryRuntime;
RTC_NOINIT_ATTR battery::Journal rtcBattery;
bool enabled=false,renderFault=false,dirty=true,forceFull=true,wasBusy=false;
bool pendingPartial=false,partialRequested=false;
bool patternMode=false;
uint8_t patternId=0;
#ifdef WATCHY_D67_FACE_D
#ifdef WATCHY_DISPLAY_SETTINGS
DisplayPreferences prefs;
RTC_NOINIT_ATTR DisplayJournal rtcDisplay;
uint8_t settingsPage=0;
bool grayEnabled=false;
bool grayTest=false;
void applyDisplay(){
  watch_round::enabled()=prefs.round;
  grayEnabled=prefs.grayActive()||grayTest;
  partialRequested=prefs.partial;
  pendingPartial=true;forceFull=dirty=true;
}
void saveDisplay(){
  const auto record=encodeDisplay(prefs);
  rtcDisplay.magic=0;rtcDisplay.flags=record.flags;rtcDisplay.complement=record.complement;
  rtcDisplay.magic=record.magic;applyDisplay();
}
void restoreDisplay(){
  const auto r=esp_reset_reason();
  const bool retained=r==ESP_RST_DEEPSLEEP||r==ESP_RST_SW||r==ESP_RST_INT_WDT||r==ESP_RST_TASK_WDT||r==ESP_RST_WDT;
  prefs=decodeDisplay(rtcDisplay,retained);
  saveDisplay();
}
#else
bool grayEnabled=true;
#endif
#else
constexpr bool grayEnabled=false;
#endif
uint32_t maintBits=UINT32_MAX;


int64_t nextDraw=0;
uint64_t submittedEpoch=0,displayedEpoch=0;
uint32_t drawnRevision=0,completedRevision=0;

bool boardOK(){
  const esp_partition_t* p=esp_ota_get_running_partition();
  return p && p->address==0x10000 && p->size==0x300000 &&
         !ESP.getPsramSize() && ESP.getFlashChipSize()==16777216;
}
void arm(){
  if(enabled||renderFault||!boardOK())return;
  if(!panel.begin()){renderFault=true;return;}
  enabled=true;dirty=true;forceFull=true;
}
void panelTrace(){
  const auto& t=panel.lastTrace();
  Serial.printf("D67 trace mode=%s waveform=0x%02x ack=%d old_known=%d ram=%d reason=%s window_bytes=%u-%u rows=%u-%u pixels=%u-%u dirty_valid=%d dirty_bytes=%u-%u dirty_rows=%u-%u old_crc=%08lx new_crc=%08lx wire_old=%08lx wire_new=%08lx W2B=%lu B2W=%lu refresh_rise_ms=%lu refresh_high_ms=%lu off_rise_ms=%lu off_high_ms=%lu ram_bytes=%lu partial_since_full=%u\n",
    t.gray?"gray4":t.partial?"partial":"full",unsigned(t.waveform),t.acknowledged,t.oldKnown,t.retainedRam,t.reason,
    unsigned(t.window.x0),unsigned(t.window.x1),unsigned(t.window.y0),unsigned(t.window.y1),
    unsigned(t.window.x0)*8,unsigned(t.window.x1)*8+7,t.dirty.valid,unsigned(t.dirty.x0),unsigned(t.dirty.x1),unsigned(t.dirty.y0),unsigned(t.dirty.y1),
    (unsigned long)t.oldCrc,(unsigned long)t.newCrc,(unsigned long)t.oldWireCrc,(unsigned long)t.newWireCrc,(unsigned long)t.whiteToBlack,(unsigned long)t.blackToWhite,
    (unsigned long)t.refreshRiseMs,(unsigned long)t.refreshHighMs,(unsigned long)t.powerOffRiseMs,(unsigned long)t.powerOffHighMs,(unsigned long)t.ramBytes,unsigned(t.partialSinceFull));
  if(t.gray)Serial.printf("D67 gray4 wire24=%08lx wire26=%08lx lut_bytes=%u\n",
    (unsigned long)t.wire24Crc,(unsigned long)t.wire26Crc,unsigned(sizeof D67GrayLut));
}
bool holdActive(){return sleep.maintenanceRemainingMs()!=0;}
void hold60(){sleep.maintenance(60000);dirty=true;}
MaintenanceView maintenance(){
  MaintenanceView v;v.usb=sleep.usbConnected();v.valid=sleep.timeValid();
  v.prefKnown=sleep.preferenceKnown();v.pref=sleep.preferenceEnabled();v.held=holdActive();v.source=sleep.timeSource();
  const auto cause=esp_sleep_get_wakeup_cause();
  v.wake=cause==ESP_SLEEP_WAKEUP_TIMER?"timer":cause==ESP_SLEEP_WAKEUP_EXT1?"keys":"reset";
  return v;
}
uint32_t maintenanceBits(){
  const auto v=maintenance();
  return unsigned(v.usb)|(unsigned(v.valid)<<1)|(unsigned(v.prefKnown)<<2)|(unsigned(v.pref)<<3)|(unsigned(v.held)<<4)|
     (unsigned(!strcmp(v.source,"rtc-warm")||!strcmp(v.source,"rtc-deep"))<<5);
}
void status(){
  const auto p=esp_ota_get_running_partition();
  Serial.printf("Zhiyu v013 staged app=%lx cap=%lu flash=%u psram=%u epoch=%llu uptime_us=%lld panel=%d busy=%d fault=%d full=%lu partial=%lu requested_partial=%d rtc_partial=0 pattern=%d pattern_id=%u frame=%lu/%lu displayed_epoch=%llu keys=%d%d%d%d\n",
   p?(unsigned long)p->address:0ul,p?(unsigned long)p->size:0ul,ESP.getFlashChipSize(),ESP.getPsramSize(),
   (unsigned long long)sleep.epoch(),(long long)esp_timer_get_time(),enabled,panel.busy(),renderFault||panel.fault(),
   (unsigned long)panel.fullCount(),(unsigned long)panel.partialCount(),partialRequested,patternMode,unsigned(patternId),
   (unsigned long)completedRevision,(unsigned long)drawnRevision,(unsigned long long)displayedEpoch,
   digitalRead(7),digitalRead(6),digitalRead(0),digitalRead(45));
#ifdef WATCHY_D67_FACE_D
  #ifdef WATCHY_DISPLAY_SETTINGS
  Serial.printf("face=%s gray=%d requested_gray=%d requested_partial=%d effective_partial=%d gray_test=%d\n",prefs.round?"D":"stock",grayEnabled,prefs.gray,prefs.partial,panel.partialEnabled(),grayTest);
#else
  Serial.printf("face=D gray=%d gray_test=%d commands=GRAY ON/OFF/TEST\n",grayEnabled,patternMode&&patternId==4);
#endif
#endif
  sleep.status();
  if(panel.hasFrame()||panel.fault())panelTrace();
}
void action(uint8_t mask){
  if(!mask || (mask&(mask-1)) || (mask&0xf0u) || renderFault || panel.fault())return;
  Serial.printf("key dispatch mask=%u\n",unsigned(mask));
  if(patternMode){
    if(mask==2){patternMode=false;
#ifdef WATCHY_DISPLAY_SETTINGS
      grayTest=false;applyDisplay();
#endif
      nav.home(state,peripherals);forceFull=dirty=true;}
    return;
  }
  #ifdef WATCHY_DISPLAY_SETTINGS
  if(nav.state().page==mite::Page::Settings){
    if(mask==2 && settingsPage){settingsPage=0;dirty=true;return;}
    if(!settingsPage&&mask!=2){
      if(mask==4)settingsPage=1;
      else if(mask==8)settingsPage=2;
      dirty=true;return;
    }
    if(settingsPage==2){
      if(mask==4)prefs.round=!prefs.round;
      else if(mask==1)prefs.gray=!prefs.gray;
      else if(mask==8)prefs.partial=!prefs.partial;
      saveDisplay();return;
    }
  }
#endif
  if(nav.state().page==mite::Page::Settings&&mask!=2){
    if(mask==4){if(enabled&&!panel.fault()&&!renderFault)sleep.setEnabled(true);}
    else if(mask==8)sleep.setEnabled(false);
    else if(mask==1)hold60();
    dirty=true;return;
  }
  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);
  if(a.intent!=mite::Intent::None)Serial.println("intent locked");
  dirty=true;
}
bool batteryIdle(){
  return enabled&&!renderFault&&!panel.fault()&&!panel.busy()&&!dirty&&!pendingPartial&&!patternMode&&completedRevision==drawnRevision&&drawnRevision;
}
void applyBattery(battery::Observation o){
  if(state.batteryBarsKnown==o.known&&state.batteryBars==o.bars&&state.chargingKnown==o.chargeKnown&&state.charging==o.charging)return;
  state.batteryBarsKnown=o.known;state.batteryBars=o.bars;state.chargingKnown=o.chargeKnown;state.charging=o.charging;
  if(nav.state().page==mite::Page::Home)dirty=true;
}
void saveBatteryJournal(){
  const auto j=batteryRuntime.journal();
  rtcBattery.magic=0;rtcBattery.sampleEpoch=j.sampleEpoch;rtcBattery.calibration=j.calibration;
  rtcBattery.flags=j.flags;rtcBattery.bars=j.bars;rtcBattery.checksum=j.checksum;rtcBattery.complement=j.complement;
  rtcBattery.magic=j.magic;
}
void restoreBattery(){
  const auto reset=esp_reset_reason();
  const bool deep=reset==ESP_RST_DEEPSLEEP&&sleep.restored();
  const bool warm=(reset==ESP_RST_SW||reset==ESP_RST_INT_WDT||reset==ESP_RST_TASK_WDT||reset==ESP_RST_WDT)&&sleep.timeValid();
  const auto o=batteryRuntime.restore(rtcBattery,deep||warm,deep,sleep.epoch(),!sleep.batteryUsbClear());
  saveBatteryJournal();applyBattery(o);
}
void commandLine(const char* b){
  sleep.activity();
  if(!strcmp(b,"D67"))arm();
  else if(!strcmp(b,"BAT RAW")){
    if(!batteryIdle()||!batteryRuntime.raw(millis(),!sleep.batteryUsbClear()))Serial.println("BAT RAW rejected: wait for healthy idle frame and rate limit");
  }
  else if(!strcmp(b,"BAT ON")){
    if(!batteryIdle()||!batteryRuntime.start())Serial.println("BAT ON rejected: healthy idle frame required");
    else {saveBatteryJournal();Serial.println("BAT ON: rough voltage bars, not measured SOC; retained in verified RTC");}
  }
  else if(!strcmp(b,"BAT OFF")){batteryRuntime.stop();saveBatteryJournal();applyBattery(battery::Observation{});Serial.println("BAT OFF");}
  else if(!strcmp(b,"REFRESH")){dirty=true;forceFull=true;}
  else if(!strcmp(b,"HOME")){if(patternMode)forceFull=true;patternMode=false;
#ifdef WATCHY_DISPLAY_SETTINGS
    grayTest=false;applyDisplay();
#endif
    nav.home(state,peripherals);dirty=true;}
  else if(!strcmp(b,"SLEEP ON")){
    if(!enabled||renderFault||panel.fault())Serial.println("SLEEP rejected: panel/board not healthy");
    else if(!sleep.setEnabled(true))Serial.println("SLEEP preference rejected");
    if(nav.state().page==mite::Page::Settings)dirty=true;
  }else if(!strcmp(b,"SLEEP OFF")){sleep.setEnabled(false);if(nav.state().page==mite::Page::Settings)dirty=true;}
  else if(!strcmp(b,"SLEEP HOST ON")||!strcmp(b,"SLEEP HOST OFF")){
    const bool on=!strcmp(b,"SLEEP HOST ON");
    if(!enabled||renderFault||panel.fault()||!sleep.restoreHostPreference(on))Serial.println("HOST PREF rejected");
    if(nav.state().page==mite::Page::Settings)dirty=true;
  }
  else if(!strcmp(b,"MAINT"))hold60();
  else if(!strcmp(b,"RESTART")){
    if(!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||!panel.prepareSleep())
      Serial.println("RESTART rejected: wait for healthy idle frame");
    else { (void)sleep.epoch(); Serial.println("RESTART software"); Serial.flush(); delay(30); ESP.restart(); }
  }
#ifdef WATCHY_DISPLAY_SETTINGS
  else if(!strcmp(b,"FACE STOCK")||!strcmp(b,"FACE D")){
    prefs.round=!strcmp(b,"FACE D");grayTest=false;patternMode=false;saveDisplay();nav.home(state,peripherals);
  }
#endif
#ifdef WATCHY_D67_FACE_D
  else if(!strcmp(b,"GRAY ON")||!strcmp(b,"GRAY OFF")||!strcmp(b,"GRAY TEST")){
#ifdef WATCHY_DISPLAY_SETTINGS
    grayTest=!strcmp(b,"GRAY TEST");
    if(!grayTest){prefs.gray=!strcmp(b,"GRAY ON");if(prefs.gray)prefs.round=true;saveDisplay();}
    else applyDisplay();
    patternMode=grayTest;patternId=patternMode?4:0;
    nav.home(state,peripherals);
#else
    grayEnabled=strcmp(b,"GRAY OFF")!=0;
    partialRequested=false;pendingPartial=true;
    patternMode=!strcmp(b,"GRAY TEST");
    patternId=patternMode ? 4 : 0;
    nav.home(state,peripherals);
#endif
    forceFull=dirty=true;
  }
#endif
  else if(!strcmp(b,"PARTIAL ON")){
    #ifdef WATCHY_DISPLAY_SETTINGS
    prefs.partial=true;saveDisplay();
#else
    if(grayEnabled)Serial.println("PARTIAL rejected: use GRAY OFF first");
    else {partialRequested=true;pendingPartial=true;forceFull=dirty=true;}
#endif
  }
  else if(!strcmp(b,"PARTIAL RTC ON")||!strcmp(b,"PARTIAL RTC OFF"))Serial.println("C2 disabled: await visible C1 acceptance");
  else if(!strcmp(b,"PARTIAL OFF")){
#ifdef WATCHY_DISPLAY_SETTINGS
    prefs.partial=false;saveDisplay();
#else
    partialRequested=false;pendingPartial=true;forceFull=dirty=true;
#endif
  }
  else if(!strcmp(b,"PATTERN OFF")){patternMode=false;
#ifdef WATCHY_DISPLAY_SETTINGS
    grayTest=false;applyDisplay();
#endif
    nav.home(state,peripherals);forceFull=dirty=true;}
  else if(strlen(b)==9&&!strncmp(b,"PATTERN ",8)&&b[8]>='0'&&b[8]<='3'){
    if(!patternMode||b[8]=='0')forceFull=true;
#ifdef WATCHY_DISPLAY_SETTINGS
    if(grayTest){grayTest=false;applyDisplay();}
#endif
    patternMode=true;patternId=uint8_t(b[8]-'0');dirty=true;
  }
  else if(b[0]=='T'&&strlen(b)==11&&strspn(b+1,"0123456789")==10){
    if(sleep.setEpoch(strtoull(b+1,nullptr,10))){dirty=true;forceFull=true;}
    else Serial.println("TIME rejected");
  }else if(strcmp(b,"STATUS"))Serial.println("commands: STATUS, T<10-digit UTC>, HOME, REFRESH, SLEEP ON/OFF, SLEEP HOST ON/OFF, MAINT, RESTART, PARTIAL ON/OFF, PATTERN 0-3/OFF, D67");
  status();
}
void input(){
  static char buf[32];static unsigned n=0;
  // Prevent a noisy serial client from starving button polling or BUSY service.
  for(unsigned k=0;k<64&&Serial.available();++k){
    int c=Serial.read();if(c=='\r')continue;
    if(c!='\n'){if(n<sizeof buf-1)buf[n++]=char(c);else n=sizeof buf;continue;}
    if(n>=sizeof buf){n=0;continue;}
    buf[n]=0;n=0;if(buf[0])commandLine(buf);
  }
}
// v0.13 removes the cross-deep frame cache. Every MCU wake starts with full
// refresh; no RTC frame adoption until true visible C1 acceptance.
void tick(){
  (void)sleep.batteryUsbClear(); // observe RX before input drains available bytes
  input();
  const uint64_t epoch=sleep.epoch();
  if((epoch/60!=state.nowEpochSeconds/60 || (!epoch)!=(!state.nowEpochSeconds)) && nav.state().page==mite::Page::Home)dirty=true;
  state.nowEpochSeconds=epoch;
  action(sleep.pollKeys());
  if(nav.state().page==mite::Page::Settings){
    const uint32_t bits=maintenanceBits();if(bits!=maintBits){maintBits=bits;dirty=true;}
  }else {maintBits=UINT32_MAX;
#ifdef WATCHY_DISPLAY_SETTINGS
    settingsPage=0;
#endif
  }
  if(enabled){
    panel.tick();
    if(wasBusy&&!panel.busy()){
      if(panel.fault()){
        Serial.printf("D67 fault=%s; sleep blocked; service USB remains available\n",panel.lastError());
        sleep.inhibit("panel-fault");panelTrace();
      }else{
        completedRevision=drawnRevision;displayedEpoch=submittedEpoch;
        Serial.printf("D67 ACK frame=%lu full=%lu partial=%lu epoch=%llu; inspect glass\n",(unsigned long)completedRevision,(unsigned long)panel.fullCount(),(unsigned long)panel.partialCount(),(unsigned long long)displayedEpoch);
        panelTrace();
      }
    }
    wasBusy=panel.busy();
    if(!panel.busy()&&pendingPartial){
      panel.partialEnabled(partialRequested&&!grayEnabled);pendingPartial=false;
      Serial.printf("D67 experimental partial=%d C2=disabled\n",partialRequested);
    }
    // Observe even during panel refresh: the next frame must erase any old bar
    // as soon as a USB host or recent RX/host observation closes the guard.
    const bool usbClear=sleep.batteryUsbClear();
    if(!usbClear&&(state.batteryBarsKnown||state.chargingKnown||(batteryRuntime.journal().flags&2u))){batteryRuntime.invalidateCache();saveBatteryJournal();applyBattery(battery::Observation{});}
    if(batteryRuntime.clockInvalid(epoch)){batteryRuntime.invalidateTime();saveBatteryJournal();applyBattery(battery::Observation{});}
    // Sample only in acknowledged idle state. Recheck live USB status before,
    // throughout and after acquisition, not just this loop's first observation.
    if(usbClear&&batteryIdle()){
      battery::Observation observed;
      if(batteryRuntime.poll(millis(),epoch,[]{return sleep.batteryUsbClear();},observed)){saveBatteryJournal();applyBattery(observed);}
    }
    if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw){
      // Never publish a frame until the real refresh transaction completes successfully.
      mite::Options options;options.utcOffsetSeconds=8*3600;
      mite_zh::RenderReport r;
      const uint8_t *edges=nullptr;
#ifdef WATCHY_D67_FACE_D
      auto &coverage=watch_round::coverage();
      static_assert(sizeof coverage.edges==sizeof frame.data,"D67 plane size mismatch");
      coverage.clear();
      if(grayEnabled && (patternMode ? patternId==4 : nav.state().page==mite::Page::Home))
        edges=coverage.edges;
      if(patternMode && patternId==4){
        d67GrayPattern(frame.data,coverage.edges);
        r.rendered=true;
      }else
#endif
      if(patternMode){d67TestPattern(frame.data,patternId);r.rendered=true;}
      else if(nav.state().page==mite::Page::Settings){
#ifdef WATCHY_DISPLAY_SETTINGS
        if(settingsPage!=1)r=renderDisplayMenu(settingsPage==2,prefs,frame);
        else
#endif
        r=renderMaintenance(maintenance(),frame);
      }
      else r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options);
#ifdef WATCHY_D67_FACE_D
      if(coverage.clipped)++r.clippedPixels;
#endif
      Serial.printf("page=%u render=%d forbidden=%u clip=%u missing=%u\n",unsigned(nav.state().page),r.rendered,r.forbiddenCalls,r.clippedPixels,r.missingStaticGlyphs);
      if(!r.rendered||r.forbiddenCalls||r.clippedPixels||r.missingStaticGlyphs){renderFault=true;sleep.inhibit("render-fault");Serial.println("render rejected");}
      else if(panel.request(frame.data,forceFull,edges)){
        ++drawnRevision;submittedEpoch=epoch;forceFull=false;dirty=false;wasBusy=panel.busy();
        // Unchanged framebuffer request may complete synchronously.
        if(!wasBusy){completedRevision=drawnRevision;displayedEpoch=submittedEpoch;}
        nextDraw=esp_timer_get_time()+150000; // brief input coalescing, not a frame-rate target
      }
    }
    if(!renderFault&&!panel.fault()&&!dirty&&!pendingPartial&&completedRevision==drawnRevision && drawnRevision!=0){
      const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive();
      if(sleep.wantsSleep(idle,displayedEpoch)){
        if(panel.prepareSleep())sleep.trySleep(panel.readyForSleep(),idle,displayedEpoch);
      }
    }
  }
  delay(5); // while awake; actual timer/EXT1 wakes are handled by SleepRuntime
}
}
void setup(){
  Serial.begin(115200);
  lab::sleep.begin();
  lab::restoreBattery();
#ifdef WATCHY_DISPLAY_SETTINGS
  lab::restoreDisplay();
#endif
  lab::arm();
  // Keep initial draw delay short on verified timer wake while preserving USB on cold boot.
  lab::nextDraw=esp_timer_get_time()+300000;
  lab::status();
}
void loop(){lab::tick();}
