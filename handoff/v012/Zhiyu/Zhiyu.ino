#include "ui/mite_theme_zh/adapter.hpp"
#include <sys/time.h>
#include <esp_timer.h>
#include <esp_ota_ops.h>
#include <SPI.h>
#include "d67_panel.hpp"
#include "sleep_runtime.hpp"
#include "frame_retention.hpp"
#include <esp_attr.h>

#if !CONFIG_IDF_TARGET_ESP32S3 || defined(BOARD_HAS_PSRAM) || CONFIG_SPIRAM_BOOT_INIT || !ARDUINO_USB_MODE || !ARDUINO_USB_CDC_ON_BOOT
#error Incorrect board configuration
#endif
// Preserve the original application's storage: never let Arduino auto-format factory NVS.
extern "C" esp_err_t __wrap_nvs_flash_init(){ return ESP_ERR_NOT_SUPPORTED; }

namespace lab {
using namespace watchy;
State state{};
mite2::Navigator nav;
mite::Peripherals peripherals;  // no physical peripheral authorizations in v0.12
hal::Frame frame;
D67Panel panel;
SleepRuntime sleep;
bool enabled=false,renderFault=false,dirty=true,forceFull=true,wasBusy=false;
bool pendingPartial=false,partialRequested=false,rtcPartialRequested=false;
// 5028 bytes retained only in the explicit stage-C experiment; cold reset never adopts it.
RTC_DATA_ATTR RetainedPanelFrame retainedPanel{};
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
void status(){
  const auto p=esp_ota_get_running_partition();
  Serial.printf("Zhiyu v012 staged app=%lx cap=%lu flash=%u psram=%u epoch=%llu uptime_us=%lld panel=%d busy=%d fault=%d full=%lu partial=%lu requested_partial=%d rtc_partial=%d frame=%lu/%lu displayed_epoch=%llu keys=%d%d%d%d\n",
   p?(unsigned long)p->address:0ul,p?(unsigned long)p->size:0ul,ESP.getFlashChipSize(),ESP.getPsramSize(),
   (unsigned long long)sleep.epoch(),(long long)esp_timer_get_time(),enabled,panel.busy(),renderFault||panel.fault(),
   (unsigned long)panel.fullCount(),(unsigned long)panel.partialCount(),partialRequested,rtcPartialRequested,
   (unsigned long)completedRevision,(unsigned long)drawnRevision,(unsigned long long)displayedEpoch,
   digitalRead(7),digitalRead(6),digitalRead(0),digitalRead(45));
  sleep.status();
}
void action(uint8_t mask){
  if(!mask || (mask&(mask-1)) || (mask&0xf0u) || renderFault || panel.fault())return;
  Serial.printf("key dispatch mask=%u\n",unsigned(mask));
  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);
  if(a.intent!=mite::Intent::None)Serial.println("intent locked");
  dirty=true;
}
void commandLine(const char* b){
  sleep.activity();
  if(!strcmp(b,"D67"))arm();
  else if(!strcmp(b,"REFRESH")){dirty=true;forceFull=true;}
  else if(!strcmp(b,"HOME")){nav.home(state,peripherals);dirty=true;}
  else if(!strcmp(b,"SLEEP ON")){
    if(!enabled || renderFault || panel.fault())Serial.println("SLEEP rejected: panel/board not healthy");
    else if(!sleep.setEnabled(true))Serial.println("SLEEP rejected: time is not synchronized");
  }else if(!strcmp(b,"SLEEP OFF")){sleep.setEnabled(false);retainedPanel.invalidate();}
  else if(!strcmp(b,"PARTIAL ON")){partialRequested=true;pendingPartial=true;}
  else if(!strcmp(b,"PARTIAL RTC ON")){rtcPartialRequested=true;partialRequested=true;pendingPartial=true;}
  else if(!strcmp(b,"PARTIAL RTC OFF")){rtcPartialRequested=false;retainedPanel.invalidate();}
  else if(!strcmp(b,"PARTIAL OFF")){rtcPartialRequested=false;partialRequested=false;retainedPanel.invalidate();pendingPartial=true;forceFull=true;dirty=true;}
  else if(b[0]=='T'&&strlen(b)==11&&strspn(b+1,"0123456789")==10){
    if(sleep.setEpoch(strtoull(b+1,nullptr,10))){dirty=true;forceFull=true;retainedPanel.invalidate();}
    else Serial.println("TIME rejected");
  }else if(strcmp(b,"STATUS"))Serial.println("commands: STATUS, T<10-digit UTC>, HOME, REFRESH, SLEEP ON/OFF, PARTIAL ON/OFF, PARTIAL RTC ON/OFF, D67");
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
// SleepRuntime invokes this only immediately before entering deep sleep, after
// its first gates, and rechecks USB, keys and minute boundary after the callback.
// No stale record is adopted without the SleepRuntime verified deep-wake sequence.
void beforeDeepSleep(uint32_t seq){
  retainedPanel.invalidate();
  if(!rtcPartialRequested||!partialRequested||!panel.readyForSleep())return;
  uint8_t count=0;uint32_t age=0;
  if(panel.copyBaseline(retainedPanel.pixels,count,&age))
    retainedPanel.seal(seq,count,age,sleep.epoch());
}
void restorePanel(){
  uint32_t age=0;
  if(enabled&&sleep.restored()&&retainedPanel.restore(sleep.sleepSequence(),sleep.epoch(),age)){
    if(panel.restoreBaseline(retainedPanel.pixels,uint8_t(retainedPanel.count),age)){
      rtcPartialRequested=true;partialRequested=true;panel.partialEnabled(true);
      forceFull=false;
      Serial.printf("D67 prior baseline CRC/seq verified count=%lu age_ms=%lu; experimental rehydration\n",
        (unsigned long)retainedPanel.count,(unsigned long)age);
    }
  }
  retainedPanel.invalidate(); // one-use token (including cold boot or invalid CRC)
}
void tick(){
  input();
  const uint64_t epoch=sleep.epoch();
  if((epoch/60!=state.nowEpochSeconds/60 || (!epoch)!=(!state.nowEpochSeconds)) && nav.state().page==mite::Page::Home)dirty=true;
  state.nowEpochSeconds=epoch;
  action(sleep.pollKeys());
  if(enabled){
    panel.tick();
    if(wasBusy&&!panel.busy()){
      if(panel.fault()){
        Serial.printf("D67 fault=%s; sleep blocked; service USB remains available\n",panel.lastError());
        sleep.setEnabled(false);retainedPanel.invalidate();
      }else{
        completedRevision=drawnRevision;displayedEpoch=submittedEpoch;
        Serial.printf("D67 ACK frame=%lu full=%lu partial=%lu epoch=%llu; inspect glass\n",(unsigned long)completedRevision,(unsigned long)panel.fullCount(),(unsigned long)panel.partialCount(),(unsigned long long)displayedEpoch);
      }
    }
    wasBusy=panel.busy();
    if(!panel.busy()&&pendingPartial){
      panel.partialEnabled(partialRequested);pendingPartial=false;
      Serial.printf("D67 experimental partial=%d retained=%d\n",partialRequested,rtcPartialRequested);
    }
    if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw){
      // Never publish a frame until the real refresh transaction completes successfully.
      mite::Options options;options.utcOffsetSeconds=8*3600;
      auto r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options);
      Serial.printf("page=%u render=%d forbidden=%u clip=%u missing=%u\n",unsigned(nav.state().page),r.rendered,r.forbiddenCalls,r.clippedPixels,r.missingStaticGlyphs);
      if(!r.rendered||r.forbiddenCalls||r.clippedPixels||r.missingStaticGlyphs){renderFault=true;sleep.setEnabled(false);retainedPanel.invalidate();Serial.println("render rejected");}
      else if(panel.request(frame.data,forceFull)){
        ++drawnRevision;submittedEpoch=epoch;forceFull=false;dirty=false;wasBusy=panel.busy();
        // Unchanged framebuffer request may complete synchronously.
        if(!wasBusy){completedRevision=drawnRevision;displayedEpoch=submittedEpoch;}
        nextDraw=esp_timer_get_time()+150000; // brief input coalescing, not a frame-rate target
      }
    }
    if(!renderFault&&!panel.fault()&&!dirty&&!pendingPartial&&completedRevision==drawnRevision && drawnRevision!=0){
      sleep.trySleep(panel.readyForSleep(),nav.state().page==mite::Page::Home,displayedEpoch,beforeDeepSleep);
    }
  }
  delay(5); // while awake; actual timer/EXT1 wakes are handled by SleepRuntime
}
}
void setup(){
  Serial.begin(115200);
  lab::sleep.begin();
  lab::arm();
  lab::restorePanel();
  // Keep initial draw delay short on verified timer wake while preserving USB on cold boot.
  lab::nextDraw=esp_timer_get_time()+300000;
  lab::status();
}
void loop(){lab::tick();}
