"""Health stage: source archive remains unchanged, explicit opt-in only."""
from pathlib import Path
import shutil

def install(base, work, target):
    for f in ('health.hpp','health.cpp'):
        shutil.copy2(base/'extensions/health'/f,target/'src'/f)
    def edit(p,a,b):
        s=p.read_text()
        if s.count(a)!=1:raise SystemExit('health source drift: '+str(p)+': '+a[:80])
        p.write_text(s.replace(a,b))
    # Existing quality gate remains unchanged. Explicit physical candidate HR
    # is allowed for this experimental UI; physical SpO2 still requires actual
    # validated calibration. Session's verified physical-start gate unchanged.
    edit(target/'src/health.hpp','bool verifiedPhysical=false;', 'bool verifiedPhysical=false;\n    bool experimentalPhysical=false;')
    edit(target/'src/health.cpp','(source==Source::Physical&&!p.verifiedPhysical))return out;',
         '(source==Source::Physical&&!p.verifiedPhysical&&!p.experimentalPhysical))return out;')
    ui=work/'dep_src/ui/mite_inspired/mite_ui.hpp'
    edit(ui,'struct HealthView {','enum class OxygenReference:uint8_t { None, FingerComparison, WristUncalibrated };\nstruct HealthView {')
    edit(ui,'    uint16_t bpm=0;','    uint16_t bpm=0,ratioMilli=0;\n    uint8_t spo2ReferencePct=0; OxygenReference oxygenReference=OxygenReference::None; // non-medical experimental display only\n    uint8_t backgroundMinutes=0;bool backgroundVerified=false,cachedResult=false;uint16_t sampleAgeMinutes=0;')
    zh=work/'dep_src/ui/mite_theme_zh/adapter.cpp'
    edit(zh,'#include "adapter.hpp"','#include "adapter.hpp"\n#include "ppg_reference_curve.hpp"')
    edit(zh,'char b[24],o[18];const bool hr=bpmValid(h),ox=oxygenValid(h);',
         'char b[40],o[18];const bool hr=bpmValid(h),ox=oxygenValid(h);\n const bool ref=hr&&!ox&&!h.synthetic&&(h.oxygenReference==OxygenReference::FingerComparison||h.oxygenReference==OxygenReference::WristUncalibrated)&&h.spo2ReferencePct&&h.spo2ReferencePct==lab::spo2ref::referencePercentMilli(h.ratioMilli);')
    edit(zh,'if(ox)std::snprintf(o,sizeof o,"%u",unsigned(h.spo2Pct));',
         'if(ox||ref)std::snprintf(o,sizeof o,"%u",unsigned(ox?h.spo2Pct:h.spo2ReferencePct));')
    edit(zh,'center("血氧",148,65,body,90);','center(ref?"血氧参考":"血氧",148,65,body,90);')
    edit(zh,'}else center(h.phase==HealthPhase::Result&&!ox?"血氧未验证":status,100,141,sm);',
         '''}else if(h.phase==HealthPhase::Result&&!ox&&h.ratioMilli){
  const char* label=ref?(h.oxygenReference==OxygenReference::WristUncalibrated?"腕部未标定":"指腹参考"):"血氧未验证";
  std::snprintf(b,sizeof b,"%s R=%u.%03u",label,unsigned(h.ratioMilli/1000),unsigned(h.ratioMilli%1000));
  center(b,100,141,sm);
 }else center(h.phase==HealthPhase::Result&&!ox?"仅心率 R--":h.phase==HealthPhase::Off?"请用指腹测量":status,100,141,sm);''')
    edit(zh,' center("非医疗 仅参考",100,168,sm);', ''' if(h.backgroundVerified){
  if(h.backgroundMinutes)std::snprintf(b,sizeof b,"BG %um / UP DN",unsigned(h.backgroundMinutes));
  else std::snprintf(b,sizeof b,"BG OFF / UP DN");
 }else std::snprintf(b,sizeof b,"BG LOCK");
 if(h.cachedResult)std::snprintf(o,sizeof o,"%um",unsigned(h.sampleAgeMinutes));
 else o[0]=0;
 left(b,8,155,sm,184);if(o[0])right(o,192,155,sm,132);
 center("非医疗 仅参考",100,171,sm);''')
    return '-I'+str(target/'src')+' -I'+str(target)+' -DWATCHY_HEALTH_RUNTIME=1'

def patch_home(work):
    # The final staged stockface has its 200x200 raster/metric helpers.
    # Raw source-only PPG unit tests do not require the face overlay.
    def edit(path,a,b):
        text=path.read_text()
        if text.count(a)!=1:raise SystemExit('health home drift: '+str(path)+': '+a[:80])
        path.write_text(text.replace(a,b))
    # Stock/rounded faces already have an HR/oxygen slot. Preserve clinical
    # flags and geometry; prefix experimental oxygen with a compact tilde.
    # Other merchant faces remain unchanged.
    home=work/'dep_src/ui/mite_theme_stockface/home.cpp'
    edit(home,'#include "../mite_theme_stockface/home.hpp"','#include "../mite_theme_stockface/home.hpp"\n#include "ppg_reference_curve.hpp"')
    edit(home,'bool oxValid(const HealthView&h){return healthValid(h)&&h.spo2Valid&&h.spo2Pct>0&&h.spo2Pct<=100;}',
         '''bool oxValid(const HealthView&h){return healthValid(h)&&h.spo2Valid&&h.spo2Pct>0&&h.spo2Pct<=100;}
bool oxReference(const HealthView&h){
 return hrValid(h)&&!oxValid(h)&&!h.synthetic&&
  (h.oxygenReference==OxygenReference::FingerComparison||h.oxygenReference==OxygenReference::WristUncalibrated)&&
  h.spo2ReferencePct&&h.spo2ReferencePct==lab::spo2ref::referencePercentMilli(h.ratioMilli);
}''')
    edit(home," if(c=='/')return (h+1)/3+2;", " if(c=='/')return (h+1)/3+2;\n if(c=='~')return 6;")
    edit(home,"   afterSlash=true;\n  }else{", '''   afterSlash=true;
  }else if(*t=='~'){
   const int y=baseline-height/2;
   mDisplay.drawLine(x+1,y,x+2,y-1,FOREGROUND_COLOR);
   mDisplay.drawLine(x+3,y,x+4,y-1,FOREGROUND_COLOR);
   p.all.add(x+1,y-1);p.all.add(x+4,y);
  }else{''')
    edit(home,'if(oxValid(h))std::snprintf(ox,sizeof ox,"%u",unsigned(h.spo2Pct));',
         'if(oxValid(h))std::snprintf(ox,sizeof ox,"%u",unsigned(h.spo2Pct));\n else if(oxReference(h))std::snprintf(ox,sizeof ox,"~%u",unsigned(h.spo2ReferencePct));')
    edit(home,'if(!oxValid(h))p.oxygen=Ink();','if(!oxValid(h)&&!oxReference(h))p.oxygen=Ink();')

def patch_entry(path):
    # Run after steps overlay, since health shares StepRuntime for physical motion.
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit('health entry drift: '+a[:100])
        text=text.replace(a,b)
    edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "ppg_runtime.hpp"\n#include "ppg_background.hpp"')
    # Steps overlay supplies SensorI2c and StepRuntime declarations.
    if 'StepRuntime stepRuntime(sensorBus,&rtcStepPower);' not in text:raise SystemExit('Health requires actual steps runtime and shared bus')
    edit('StepRuntime stepRuntime(sensorBus,&rtcStepPower);','''StepRuntime stepRuntime(sensorBus,&rtcStepPower);
RTC_NOINIT_ATTR PpgRetained rtcPpg;
PpgRuntime<SensorI2c,StepRuntime> healthRuntime(sensorBus,stepRuntime,rtcPpg);
RTC_NOINIT_ATTR ppgbg::Journal rtcPpgBackground;
ppgbg::Schedule ppgSchedule;
ppgbg::Sample healthMinuteSample{};
uint64_t healthPublishedMinute=UINT64_MAX;
bool healthBackgroundActive=false,healthManualActive=false,healthInteraction=false;
ppg::AdcChoice nextManualAdc=ppg::AdcChoice::Auto;
uint32_t healthLastInteraction=0;''')
    edit('void action(uint8_t mask){','''bool healthPowerSafe(){
  return sleep.usbConnected()||!state.batteryBarsKnown||state.batteryBars>0;
}
bool healthAllowed(){
  return enabled&&!renderFault&&!panel.fault()&&!patternMode&&healthPowerSafe()&&
      (!stepRuntime.running()||stepRuntime.backgroundRunning())&&!stepRuntime.unsafe()
#ifdef WATCHY_BLE_RUNTIME
      &&!bleOwner.awakeRequired()
#endif
#ifdef WATCHY_WIFI_RUNTIME
      &&!wifiOwner.awakeRequired()
#endif
      ;
}
bool healthBackgroundAllowed(){
  return healthAllowed()&&ppgSchedule.batteryAllowed(!sleep.batteryUsbClear(),state.batteryBarsKnown,state.batteryBars)&&
      sleep.timeValid()&&!holdActive()&&nav.state().page==mite::Page::Home&&
      (!healthInteraction||uint32_t(millis()-healthLastInteraction)>=30000);
}
void saveHealthSchedule(){
  const auto j=ppgSchedule.journal();
  rtcPpgBackground.magic=0;
  rtcPpgBackground.flags=j.flags;rtcPpgBackground.lastEpoch=j.lastEpoch;rtcPpgBackground.nextEpoch=j.nextEpoch;
  rtcPpgBackground.resultEpoch=j.resultEpoch;rtcPpgBackground.bpm=j.bpm;
  rtcPpgBackground.ratio=j.ratio;rtcPpgBackground.checksum=j.checksum;
  rtcPpgBackground.magic=j.magic;
}
void restoreHealthSchedule(){
  ppgSchedule.restore(rtcPpgBackground,esp_reset_reason()==ESP_RST_DEEPSLEEP&&sleep.restored()&&sleep.timeValid(),sleep.epoch());
  saveHealthSchedule();
}
bool healthViewChanged(const mite::HealthView& a,const mite::HealthView& b){
  return a.phase!=b.phase||a.signal!=b.signal||a.progressPct/25!=b.progressPct/25||
    a.manualStartAllowed!=b.manualStartAllowed||a.sampleFresh!=b.sampleFresh||
    a.heartRateValid!=b.heartRateValid||a.spo2Valid!=b.spo2Valid||a.stopRequired!=b.stopRequired||
    a.bpm!=b.bpm||a.spo2Pct!=b.spo2Pct||a.ratioMilli!=b.ratioMilli||
    a.spo2ReferencePct!=b.spo2ReferencePct||a.oxygenReference!=b.oxygenReference||
    a.backgroundMinutes!=b.backgroundMinutes||a.backgroundVerified!=b.backgroundVerified||
    a.cachedResult!=b.cachedResult||a.sampleAgeMinutes!=b.sampleAgeMinutes;
}
void syncHealth(){
  healthRuntime.availability(healthAllowed());
  auto v=healthRuntime.view();
  const auto page=nav.state().page;
  // Suppress background progress/nav changes; only a fault with unverified
  // shutdown may override the face. Background success becomes visible at the
  // next ordinary minute refresh, never a special e-paper transaction.
  if(!v.stopRequired&&(healthBackgroundActive||(page==mite::Page::Home&&ppgSchedule.interval()))){
    v={};
    if(healthMinuteSample.valid){
      v.phase=mite::HealthPhase::Result;v.signal=mite::Signal::Good;v.sampleFresh=v.heartRateValid=true;
      v.bpm=healthMinuteSample.bpm;v.ratioMilli=healthMinuteSample.ratio;
      v.spo2ReferencePct=spo2ref::referencePercentMilli(v.ratioMilli);
      if(v.spo2ReferencePct)v.oxygenReference=mite::OxygenReference::WristUncalibrated;
      v.cachedResult=true;v.sampleAgeMinutes=healthMinuteSample.ageMinutes;
    }
    v.manualStartAllowed=healthAllowed()&&!healthRuntime.awakeRequired();
  }else if(!v.stopRequired&&!healthManualActive&&page==mite::Page::Health&&ppgSchedule.interval()&&!v.sampleFresh){
    const auto current=ppgSchedule.latest(sleep.epoch());
    if(current.valid){
      v.phase=mite::HealthPhase::Result;v.signal=mite::Signal::Good;v.sampleFresh=v.heartRateValid=true;
      v.bpm=current.bpm;v.ratioMilli=current.ratio;v.cachedResult=true;v.sampleAgeMinutes=current.ageMinutes;
      v.spo2ReferencePct=spo2ref::referencePercentMilli(v.ratioMilli);
      if(v.spo2ReferencePct)v.oxygenReference=mite::OxygenReference::WristUncalibrated;
    }
  }
  v.backgroundMinutes=ppgSchedule.interval();v.backgroundVerified=ppgSchedule.verified();
  const auto old=peripherals.health;
  const bool changed=healthViewChanged(old,v);
  peripherals.health=v;
  if(changed){
    nav.reconcile(state,peripherals);
    if(nav.state().page==mite::Page::Health||v.stopRequired||
       (nav.state().page==mite::Page::Home&&(old.bpm!=v.bpm||old.sampleFresh!=v.sampleFresh||old.heartRateValid!=v.heartRateValid||old.spo2Valid!=v.spo2Valid||old.spo2ReferencePct!=v.spo2ReferencePct||old.oxygenReference!=v.oxygenReference)))dirty=true;
  }
}
void stopHealthBackground(){
  if(!healthBackgroundActive)return;
  healthRuntime.cancel(millis());healthBackgroundActive=false;syncHealth();
}
bool healthConfigure(uint8_t minutes){
  if(healthManualActive)return false;
  if(healthBackgroundActive)stopHealthBackground();
  if(!ppgSchedule.configure(minutes,sleep.epoch()))return false;
  if(!minutes){healthMinuteSample={};healthRuntime.discardResult();}
  saveHealthSchedule();syncHealth();return true;
}
bool beginHealthMeasurement(bool bg){
#ifdef WATCHY_PPG_CAPTURE
  healthRuntime.captureService(millis(),sleep.usbConnected());
  // Never arm a diagnostic run through the ordinary scheduled path or while
  // an independently authorized background owner remains enabled.
  if(bg||ppgSchedule.interval()||stepSchedule.enabled()||stepRuntime.awakeRequired())healthRuntime.capture().clear();
#endif
  // Pause only a scheduled/continuous step owner, never an explicit manual session.
  if(stepRuntime.running()&&stepRuntime.backgroundRunning())stepPauseBackground();
  if(stepRuntime.running()||stepRuntime.unsafe()||!healthAllowed())return false;
  const auto adc=bg?ppg::AdcChoice::Auto:nextManualAdc;
  if(!bg)nextManualAdc=ppg::AdcChoice::Auto; // one physical session only
  const bool ok=healthRuntime.start(millis(),true,!bg,adc,bg?ppg::Purpose::WristBackground:ppg::Purpose::Finger);
  healthBackgroundActive=bg&&ok;healthManualActive=!bg&&ok;
  return ok;
}
void healthBackgroundTick(uint64_t epoch){
  // Cache once per ordinary minute. UTC jumps backward/unknown invalidate the
  // schedule and old result; forward jumps do not generate catch-up attempts.
  const uint64_t minute=sleep.timeValid()?epoch/60u:UINT64_MAX;
  if(minute!=healthPublishedMinute){
    healthPublishedMinute=minute;ppgSchedule.observeClock(sleep.timeValid()?epoch:0);
    ppgSchedule.expire(epoch);healthMinuteSample=ppgSchedule.latest(epoch);saveHealthSchedule();
  }
  if(healthRuntime.active()&&(patternMode||renderFault||panel.fault()||
     (!healthBackgroundActive&&nav.state().page!=mite::Page::Health)))healthRuntime.cancel(millis());
  if(healthBackgroundActive&&!healthBackgroundAllowed())stopHealthBackground();
  healthRuntime.poll(millis(),healthBackgroundActive?healthBackgroundAllowed():healthAllowed());
  if(!healthRuntime.active()&&(healthBackgroundActive||healthManualActive)){
    const auto& v=healthRuntime.view();
    if(!healthRuntime.awakeRequired()&&v.sampleFresh&&v.heartRateValid&&healthRuntime.diagnostics().adcChoice==ppg::AdcChoice::Auto){
      if(healthManualActive&&v.ratioMilli)ppgSchedule.verifyManual(epoch,v.bpm,v.ratioMilli,true);
      // Cache only wrist results; a HR-only fuzzy result carries R=0 and no
      // percentage, not a stale previous result or manually measured R.
      if(healthBackgroundActive)ppgSchedule.accept(epoch,v.bpm,v.ratioMilli,true);
      saveHealthSchedule();
    }
    healthBackgroundActive=healthManualActive=false;
  }
  if(ppgSchedule.due(epoch)){
    // Wait for the normal minute's frame ACK, but if resource/battery conditions
    // fail consume this slot now. No retry, no new wake source.
    const bool eligible=healthBackgroundAllowed()&&!healthRuntime.awakeRequired();
    const bool frameReady=!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision&&displayedEpoch/60u==epoch/60u;
    if(!eligible||frameReady){
      ppgSchedule.claim(epoch);saveHealthSchedule();
      if(eligible&&frameReady)beginHealthMeasurement(true);
    }
  }
  syncHealth();
}
#ifdef WATCHY_PPG_CAPTURE
void ppgCaptureCommand(const char* b){
  auto& cap=healthRuntime.capture();const uint32_t now=millis();
  const bool usb=sleep.usbConnected();cap.service(now,usb);
  // A clear is always honored; no diagnostic response is written during acquisition.
  if(!strcmp(b,"PPG CAP CLEAR")){cap.clear();if(!healthRuntime.active())Serial.println("PPGCAP CLEARED");return;}
  if(healthRuntime.active())return;
  const bool idle=!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired();
  if(!usb||!idle){Serial.println("PPGCAP REJECTED");return;}
  if(!strncmp(b,"PPG CAP ARM ",12)){
    const char* word=b+12;ppgcap::Label l=ppgcap::Label::None;
    if(!strcmp(word,"WRIST"))l=ppgcap::Label::Wrist;
    else if(!strcmp(word,"FINGERTIP"))l=ppgcap::Label::Fingertip;
    else if(!strcmp(word,"NO_CONTACT"))l=ppgcap::Label::NoContact;
    else if(!strcmp(word,"MOTION"))l=ppgcap::Label::Motion;
    else if(!strcmp(word,"CANCEL"))l=ppgcap::Label::Cancel;
    if(cap.arm(l,now,usb,idle&&!ppgSchedule.interval()&&!stepSchedule.enabled()&&healthAllowed()))
      Serial.println("PPGCAP ARMED");
    else Serial.println("PPGCAP REJECTED");
    return;
  }
  if(!strcmp(b,"PPG CAP STATUS")){Serial.printf("PPGCAP STATE %u\\n",unsigned(cap.state()));return;}
  if(!strcmp(b,"PPG CAP EXPORT")){
    if(!cap.beginExport(now,usb,idle)){Serial.println("PPGCAP REJECTED");return;}
    const auto& m=cap.meta();
    Serial.printf("PPGCAP META 1,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\\n",
      unsigned(m.count),unsigned(m.label),unsigned(m.elapsedMs),unsigned(m.accepted),unsigned(m.longest),unsigned(m.resets),
      unsigned(m.bpm),unsigned(m.ratio),unsigned(m.failure),unsigned(m.quality),unsigned(m.stage),unsigned(m.timing),
      unsigned(m.settlingRestarts),unsigned(m.quiet),unsigned(m.truncated),unsigned(m.shutdownVerified));return;
  }
  if(!strncmp(b,"PPG CAP READ ",13)){
    const char* word=b+13;
    if(!*word||strlen(word)>4||strspn(word,"0123456789")!=strlen(word)){Serial.println("PPGCAP REJECTED");return;}
    const uint16_t index=uint16_t(atoi(word));ppgcap::Row r{};
    if(!cap.row(index,r,now,usb,idle)){Serial.println("PPGCAP REJECTED");return;}
    Serial.printf("PPGCAP ROW %u,%lu,%lu,%u,%u,%u,%u,%u,%u,%u\\n",
      unsigned(index),(unsigned long)r.red,(unsigned long)r.ir,unsigned(r.pollMs),unsigned(r.segment),unsigned(r.position),
      unsigned(r.batchIndex),unsigned(r.batchSize),unsigned(r.adc),unsigned(r.flags));return;
  }
  Serial.println("PPGCAP REJECTED");
}
#endif
void action(uint8_t mask){''')
    edit('  Serial.printf("key dispatch mask=%u\\n",unsigned(mask));','''  healthInteraction=true;healthLastInteraction=millis();stopHealthBackground();
  if(nav.state().page==mite::Page::Health&&(mask==4||mask==8)&&!healthRuntime.awakeRequired()&&
     !dirty&&!panel.busy()&&drawnRevision&&completedRevision==drawnRevision){
    const uint8_t old=ppgSchedule.interval();
    const uint8_t next=!old&&mask==4?15:ppgbg::nextInterval(old,mask==4);
    healthConfigure(next);dirty=true;return;
  }
  Serial.printf("key dispatch mask=%u\\n",unsigned(mask));''')
    edit('void commandLine(const char* b){','''void commandLine(const char* b){
#ifdef WATCHY_PPG_CAPTURE
  if(!strncmp(b,"PPG CAP ",8)){ppgCaptureCommand(b);return;}
#endif''')
    edit('  input();','''#ifdef WATCHY_PPG_CAPTURE
  healthRuntime.captureService(millis(),sleep.usbConnected());
#endif
  input();''')
    # Must see already-patched step intents. Append before common intent locked message
    # in a separate if (steps may have intercepted its own intents).
    anchor='  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);'
    edit(anchor,anchor+'''
  if(a.intent==mite::Intent::StartPpg){
    // Only a physical key press, on the completed visible health screen.
    if(!dirty&&!panel.busy()&&drawnRevision&&completedRevision==drawnRevision&&healthAllowed())
      (void)beginHealthMeasurement(false);
    syncHealth();dirty=true;return;
  }
  if(a.intent==mite::Intent::CancelPpg){
    healthRuntime.cancel(millis());healthManualActive=false;syncHealth();dirty=true;return;
  }''')
    # Poll only in the existing awake loop; no new task/timer or wake sources.
    edit('  stepRuntime.tick(epoch,millis());stepSync(epoch);','  stepRuntime.tick(epoch,millis());stepSync(epoch);\n  healthBackgroundTick(epoch);')
    anchor='const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()'
    edit(anchor,anchor+'&&!healthRuntime.awakeRequired()')
    # Prevent USB RESTART while exposed (batteryIdle is also the safe restart gate).
    edit('bool batteryIdle(){\n  return enabled', 'bool batteryIdle(){\n  return !healthRuntime.awakeRequired()&&enabled')
    edit('if(!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())',
         'if(healthRuntime.awakeRequired()||!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())')
    edit('  else if(!strcmp(b,"BAT RAW")){','''  else if(!strcmp(b,"HEALTH OFF")||!strcmp(b,"HEALTH BG OFF")){
    nextManualAdc=ppg::AdcChoice::Auto;stopHealthBackground();healthRuntime.cancel(millis());healthManualActive=false;healthConfigure(0);syncHealth();
  }
  else if(!strcmp(b,"HEALTH ADC AUTO")||!strcmp(b,"HEALTH ADC 8")||!strcmp(b,"HEALTH ADC 4")){
    if(!sleep.usbConnected()||healthRuntime.awakeRequired()||stepRuntime.awakeRequired()||ppgSchedule.interval()||!healthAllowed()){
      Serial.println("HEALTH ADC rejected: USB, idle, HEALTH BG OFF required");return;
    }
    nextManualAdc=!strcmp(b,"HEALTH ADC 4")?ppg::AdcChoice::Fixed4:!strcmp(b,"HEALTH ADC 8")?ppg::AdcChoice::Fixed8:ppg::AdcChoice::Auto;
    Serial.println("HEALTH ADC: next physical manual session only; no LED or sampling-frequency change");
  }
  else if(!strcmp(b,"HEALTH BG UNKNOWN ON")||!strcmp(b,"HEALTH BG UNKNOWN OFF")){
    const bool on=!strcmp(b,"HEALTH BG UNKNOWN ON");
    if(ppgSchedule.setAllowUnknownBattery(on)){saveHealthSchedule();Serial.println("HEALTH BG unknown battery override updated");}
    else Serial.println("HEALTH BG unknown battery override rejected: verified manual and 15/30min interval required");
  }
  else if(!strcmp(b,"HEALTH BG 5")||!strcmp(b,"HEALTH BG 10")||!strcmp(b,"HEALTH BG 15")||!strcmp(b,"HEALTH BG 30")){
    if(!healthConfigure(uint8_t(atoi(b+10))))Serial.println("HEALTH BG rejected: complete verified manual measurement first");
    else Serial.println("HEALTH BG configured; ordinary minute wakes only");
  }
  else if(!strcmp(b,"BAT RAW")){''')
    edit('  sleep.status();','''  sleep.status();
  const auto& hv=healthRuntime.view();
  Serial.printf("PPG phase=%u progress=%u fault=%u awake=%d shutdown_required=%d\\n",unsigned(hv.phase),unsigned(hv.progressPct),
    unsigned(healthRuntime.failure()),healthRuntime.awakeRequired(),hv.stopRequired);
  const auto& pd=healthRuntime.diagnostics();
  Serial.printf("PPG OPT finger=%d verified=%d fifo=0x%02x red_code=%u ir_code=%u\\n",
    pd.fingerProfile,pd.configVerified,unsigned(pd.fifoConfig),unsigned(pd.redCurrent),unsigned(pd.irCurrent));
  Serial.printf("PPG Q adc=0x%02x gain_changed=%u motion_missing=%u motion_gate=%u low_red=%u low_ir=%u high_red=%u high_ir=%u accepted=%u resets=%u longest=%u quality=%u\\n",
    unsigned(pd.adcConfig),unsigned(pd.gainChanged),unsigned(pd.motionMissing),unsigned(pd.motionGate),
    unsigned(pd.lowRed),unsigned(pd.lowIr),unsigned(pd.highRed),unsigned(pd.highIr),unsigned(pd.accepted),
    unsigned(pd.windowResets),unsigned(pd.longest),unsigned(pd.quality));
  const auto& qd=pd.detail;
  Serial.printf("PPG MOT samples=%u read_failure=%u age=%u gap_gate=%u gap_observed=%u clock=%u magnitude=%u delta=%u implausible=%u unsettled=%u max_gap_ms=%u reset_motion=%u reset_optical=%u discarded=%u\\n",
    unsigned(pd.motionSamples),unsigned(pd.motionReadFailure),unsigned(pd.motionAge),unsigned(pd.motionGap),unsigned(pd.motionGapObserved),unsigned(pd.motionClock),
    unsigned(pd.motionMagnitude),unsigned(pd.motionDelta),unsigned(pd.motionImplausible),unsigned(pd.motionUnsettled),unsigned(pd.maxMotionGap),
    unsigned(pd.resetMotion),unsigned(pd.resetOptical),unsigned(pd.discardedMotion));
  Serial.printf("PPG TIME detail=%u max_loop_ms=%u max_poll_ms=%u fifo_max=%u fifo_empty=%u fifo_catchup=%u\\n",
    unsigned(pd.timing),unsigned(pd.maxLoopGap),unsigned(pd.maxPollGap),unsigned(pd.fifoMax),unsigned(pd.fifoEmpty),unsigned(pd.fifoCatchup));
  Serial.printf("PPG AMP raw_red=%u raw_ir=%u filtered_red=%u filtered_ir=%u half1_red=%u half1_ir=%u half2_red=%u half2_ir=%u weak_attempt=%d ir_attempt=%d ir_quiet=%d adc_choice=%u next_manual_adc=%u\\n",
    unsigned(qd.rawRed),unsigned(qd.rawIr),unsigned(qd.filteredRed),unsigned(qd.filteredIr),unsigned(qd.half1Red),unsigned(qd.half1Ir),
    unsigned(qd.half2Red),unsigned(qd.half2Ir),qd.weakAttempt,qd.irAttempt,pd.irQuiet,unsigned(pd.adcChoice),unsigned(nextManualAdc));
  Serial.printf("PPG STABILITY manual=%d checks=%u rejects=%u restarts=%u red=%u ir=%u mask=%u limits=%u,%u rejected_red=%u rejected_ir=%u rejected_mask=%u rejected_limits=%u,%u\\n",
    pd.settlingManual,unsigned(pd.settleChecks),unsigned(pd.settleRejects),unsigned(pd.settleRestarts),
    unsigned(pd.lastSettle.red),unsigned(pd.lastSettle.ir),unsigned(pd.lastSettle.rejectMask),unsigned(pd.lastSettle.redThresholdPermille),unsigned(pd.lastSettle.irThresholdPermille),
    unsigned(pd.lastSettleRejected.red),unsigned(pd.lastSettleRejected.ir),unsigned(pd.lastSettleRejected.rejectMask),unsigned(pd.lastSettleRejected.redThresholdPermille),unsigned(pd.lastSettleRejected.irThresholdPermille));
  Serial.printf("PPG DRIFT stage=%u full_mask=%u half_mask=%u red_full=%u ir_full=%u\\n",
    unsigned(qd.stage),unsigned(qd.fullDriftMask),unsigned(qd.halfDriftMask),unsigned(qd.redTrend.full),unsigned(qd.irTrend.full));
  Serial.printf("PPG SEG red_q=%u,%u,%u,%u ir_q=%u,%u,%u,%u red_between=%u,%u,%u ir_between=%u,%u,%u\\n",
    unsigned(qd.redTrend.quarter[0]),unsigned(qd.redTrend.quarter[1]),unsigned(qd.redTrend.quarter[2]),unsigned(qd.redTrend.quarter[3]),
    unsigned(qd.irTrend.quarter[0]),unsigned(qd.irTrend.quarter[1]),unsigned(qd.irTrend.quarter[2]),unsigned(qd.irTrend.quarter[3]),
    unsigned(qd.redTrend.between[0]),unsigned(qd.redTrend.between[1]),unsigned(qd.redTrend.between[2]),
    unsigned(qd.irTrend.between[0]),unsigned(qd.irTrend.between[1]),unsigned(qd.irTrend.between[2]));
  Serial.printf("PPG BG interval_min=%u manual_verified=%d awake_window=%d unknown_battery_allowed=%d\\n",unsigned(ppgSchedule.interval()),ppgSchedule.verified(),healthBackgroundActive,ppgSchedule.allowUnknownBattery());''')
    edit('bool stepSafe(){return enabled', 'bool stepSafe(){return !healthRuntime.awakeRequired()&&enabled')
    edit('  lab::restoreSteps();','  lab::restoreSteps();\n  if(lab::boardOK()){lab::healthRuntime.recover(millis());lab::restoreHealthSchedule();}')
    path.write_text(text)

def patch_frame_service(path):
    """Run last: existing refresh/sleep overlays still own hardware and ACKs."""
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit('health frame service drift: '+a[:100])
        text=text.replace(a,b)
    # The panel state machine continues ticking/acknowledging; only the
    # expensive construction/submission of a *new* intermediate frame waits.
    edit('if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw){',
         'if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw&&healthRuntime.frameAllowed(millis())){')
    edit('++drawnRevision;submittedEpoch=epoch;',
         'healthRuntime.frameSubmitted();++drawnRevision;submittedEpoch=epoch;')
    path.write_text(text)


def patch_capture_offline(path):
    """Diagnostic-only offline lease overlay; run last, no normal stage change."""
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit("offline PPG stage drift: "+a[:100])
        text=text.replace(a,b)
    edit('  if(!strncmp(b,"PPG CAP ARM ",12)){','''  if(!strcmp(b,"PPG CAP ARM OFFLINE")||!strncmp(b,"PPG CAP ARM OFFLINE ",20)){
    const char* word=!strcmp(b,"PPG CAP ARM OFFLINE")?"WRIST":b+20;
    ppgcap::Label l=ppgcap::Label::None;
    if(!strcmp(word,"WRIST"))l=ppgcap::Label::Wrist;
    else if(!strcmp(word,"FINGERTIP"))l=ppgcap::Label::Fingertip;
    else if(!strcmp(word,"NO_CONTACT"))l=ppgcap::Label::NoContact;
    else if(!strcmp(word,"MOTION"))l=ppgcap::Label::Motion;
    else if(!strcmp(word,"CANCEL"))l=ppgcap::Label::Cancel;
    if(cap.armOffline(l,now,usb,idle&&!ppgSchedule.interval()&&!stepSchedule.enabled()&&healthAllowed()))
      Serial.println("PPGCAP OFFLINE ARMED: unplug then start Health physically within 60s total; replug after terminal screen");
    else Serial.println("PPGCAP REJECTED");
    return;
  }
  if(!strncmp(b,"PPG CAP ARM ",12)){''')
    edit('  if(!strncmp(b,"PPG CAP READ ",13)){','''  if(!strcmp(b,"PPG CAP MEXPORT")){
    if(!cap.beginMotionExport(now,usb,idle)){Serial.println("PPGCAP REJECTED");return;}
    const auto& m=cap.motionMeta();
    Serial.printf("PPGCAP MOTMETA 1,%u,%u,%u,%u,%u,%u,%u,%u\\n",
      unsigned(m.count),unsigned(m.missing),unsigned(m.invalidTime),unsigned(m.duplicate),
      unsigned(m.nonmonotonic),unsigned(m.gaps),unsigned(m.maxGapMs),unsigned(m.truncated));return;
  }
  if(!strncmp(b,"PPG CAP MREAD ",14)){
    const char* word=b+14;
    if(!*word||strlen(word)>4||strspn(word,"0123456789")!=strlen(word)){Serial.println("PPGCAP REJECTED");return;}
    const uint16_t index=uint16_t(atoi(word));ppgcap::MotionRow r{};
    if(!cap.motionRow(index,r,now,usb,idle)){Serial.println("PPGCAP REJECTED");return;}
    Serial.printf("PPGCAP MOTROW %u,%d,%d,%d,%u,%u\\n",unsigned(index),int(r.x),int(r.y),int(r.z),unsigned(r.sampleMs),unsigned(r.pollMs));return;
  }
  if(!strncmp(b,"PPG CAP READ ",13)){''')
    edit('  healthRuntime.poll(millis(),healthBackgroundActive?healthBackgroundAllowed():healthAllowed());',
         '''  healthRuntime.poll(millis(),healthBackgroundActive?healthBackgroundAllowed():healthAllowed());
  // Confirm the detached state after verified terminal stop, or immediately
  // clear an early observed reconnection. No extra sensor read or wake.
  if(healthRuntime.capture().offline())healthRuntime.captureService(millis(),sleep.usbConnected());''')
    edit('  healthRuntime.captureService(millis(),sleep.usbConnected());\n#endif\n  input();',
         '''  healthRuntime.captureService(millis(),sleep.usbConnected());
  if(healthRuntime.capture().offline()&&(ppgSchedule.interval()||stepSchedule.enabled()||stepRuntime.running()))
    healthRuntime.capture().clear();
#endif
  input();''')
    # The sole automatic deep-sleep path's idle predicate prohibits the bounded
    # offline lease. Do NOT extend sensor awakeRequired, change user preference,
    # alter boot/restart, or add a hardware wake source. Explicit RESTART keeps
    # its original behavior (RAM capture naturally clears on reset).
    edit('const bool idle=nav.state().page==mite::Page::Home',
         'const bool idle=!healthRuntime.capture().sleepBlocked()&&nav.state().page==mite::Page::Home')
    path.write_text(text)
