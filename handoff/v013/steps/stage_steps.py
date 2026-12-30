"""Real bounded BMA422 experiment; install after display/settings/radio overlays.
No feature configuration, IRQ, power rail, flash or NVS changes.
"""
from pathlib import Path
import shutil

def install(src: Path,target: Path):
    for name in ('aos_step_detect.c','aos_step_detect.h'):
        shutil.copy2(Path(__file__).parent/name,target/name)
    def edit(p,a,b):
        s=p.read_text()
        if s.count(a)!=1:raise SystemExit('steps overlay drift: '+a[:90])
        p.write_text(s.replace(a,b))
    edit(src/'ui/mite_inspired/mite_ui.hpp','    uint32_t steps=0;','    uint32_t steps=0;\n    bool partialOnly=false; // bounded observation; never show as an all-day count on face\n    bool backgroundFace=false; // explicit sampled count; marker required on home')
    edit(src/'ui/mite_theme_stockface/home.cpp',' return s.stepsValid&&s.stepsFresh',' return (!s.partialOnly||s.backgroundFace)&&s.stepsValid&&s.stepsFresh')
    edit(src/'ui/mite_theme_stockface/home.cpp',' drawMetric(count,37,165,hpx);', ''' drawMetric(count,37,165,hpx);
 // A tiny tilde before observed sample counts distinguishes partial coverage.
 if(s.partialOnly&&s.backgroundFace&&stepsValid(s)){
  mDisplay.drawLine(31,165,32,164,FOREGROUND_COLOR);
  mDisplay.drawLine(33,164,34,165,FOREGROUND_COLOR);
  mDisplay.drawPixel(35,164,FOREGROUND_COLOR);
 }''')
    edit(src/'ui/mite_theme_zh/adapter.cpp','s.stepRunning?"计步中":"步"','s.stepRunning?"计步中":s.backgroundFace?"实验步数":s.partialOnly?"实验步数":"步"')
    return ' -DWATCHY_STEPS_RUNTIME=1'

def patch_entry(path:Path):
    s=path.read_text()
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('steps entry drift: '+a[:95])
        s=s.replace(a,b)
    edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "step_runtime.hpp"\n#include "step_schedule.hpp"')
    globals='''RTC_NOINIT_ATTR StepJournal rtcSteps;
RTC_NOINIT_ATTR StepPowerJournal rtcStepPower;
RTC_NOINIT_ATTR StepScheduleJournal rtcStepSchedule;
StepSchedule stepSchedule;
StepRuntime stepRuntime(sensorBus,&rtcStepPower);'''
    if 'SensorI2c sensorBus;' in s:
        edit('SensorI2c sensorBus;','SensorI2c sensorBus;\n'+globals)
    else:edit('SleepRuntime sleep;','SleepRuntime sleep;\nSensorI2c sensorBus;\n'+globals)
    edit('void status(){','''void saveStepJournal(uint64_t epoch){
 const auto j=stepRuntime.journal(epoch);
 rtcSteps.magic=0;rtcSteps.day=j.day;rtcSteps.count=j.count;rtcSteps.stamp=j.stamp;rtcSteps.checksum=j.checksum;rtcSteps.magic=j.magic;
}
void saveStepSchedule(){const auto j=stepSchedule.journal();rtcStepSchedule.magic=0;rtcStepSchedule.mode=j.mode;rtcStepSchedule.lastMinute=j.lastMinute;rtcStepSchedule.checked=j.checked;rtcStepSchedule.magic=j.magic;}
void restoreSteps(){
 const auto reset=esp_reset_reason();
 const bool retained=reset==ESP_RST_DEEPSLEEP||reset==ESP_RST_SW||reset==ESP_RST_INT_WDT||reset==ESP_RST_TASK_WDT||reset==ESP_RST_WDT;
 // Board partition/capacity gating must pass before any sensor I/O.
 if(!boardOK())return;
 if(!stepRuntime.recoverPower(retained))sleep.inhibit("BMA-restore-unverified");
 const auto now=sleep.epoch();stepRuntime.restore(rtcSteps,retained&&sleep.timeValid(),now);
 stepSchedule.restore(rtcStepSchedule,retained&&sleep.timeValid(),now);saveStepSchedule();
 peripherals.steps=stepRuntime.view();peripherals.steps.backgroundFace=stepSchedule.enabled();saveStepJournal(now);
}
void stepStatus(){
 Serial.printf("STEP scope=observed-not-all-day algorithm=%s mode=%u verified=%d background=%d addr=0x%02x running=%d valid=%d count=%lu stop_unverified=%d\\n",stepRuntime.experimental()?"PROMINENCE":"LEGACY",unsigned(stepSchedule.mode()),stepRuntime.manualVerified(),stepRuntime.backgroundRunning(),unsigned(stepRuntime.addr()),stepRuntime.running(),stepRuntime.known(),(unsigned long)stepRuntime.count(),stepRuntime.unsafe());
 const auto d=stepRuntime.diagnostics();
 Serial.printf("STEP DIAG elapsed_ms=%lu setup_ms=%lu polls=%lu ready_misses=%lu bus_errors=%lu invalid=%lu samples=%lu start_delay_ms=%lu max_gap_ms=%lu gaps_gt80=%lu gaps_gt160=%lu peaks=%lu amp_reject=%lu cadence_reject=%lu gate_defer=%lu gate_loss=%lu qualified_runs=%lu confirmed=%lu pending=%lu credited=%lu\\n",
  (unsigned long)d.duration,(unsigned long)d.setupMs,(unsigned long)d.polls,(unsigned long)d.notReady,(unsigned long)d.busErrors,(unsigned long)d.invalid,(unsigned long)d.good,(unsigned long)d.firstDelay,(unsigned long)d.maxGap,(unsigned long)d.gaps80,(unsigned long)d.gaps160,(unsigned long)d.detector.candidates,(unsigned long)d.detector.amplitudeRejects,(unsigned long)d.detector.cadenceRejects,(unsigned long)d.detector.deferredPeaks,(unsigned long)d.detector.lostRuns,(unsigned long)d.detector.qualifiedRuns,(unsigned long)d.detector.credited,(unsigned long)d.pending,(unsigned long)d.sessionCredits);
}
bool stepSafe(){return enabled&&!renderFault&&!panel.fault()&&!panel.busy()&&!dirty&&!pendingPartial&&!patternMode&&drawnRevision&&completedRevision==drawnRevision;}
void stepSync(uint64_t epoch,bool immediate=false){
 auto newView=stepRuntime.view();newView.backgroundFace=stepSchedule.enabled();const auto old=peripherals.steps;
 const bool change=newView.phase!=old.phase||newView.stepsValid!=old.stepsValid||newView.stepRunning!=old.stepRunning||newView.stopRequired!=old.stopRequired||newView.backgroundFace!=old.backgroundFace;
 static uint32_t lastPublish=0;static uint64_t lastMinute=0;
 const bool minute=epoch/60!=lastMinute;lastMinute=epoch/60;
 if(change||immediate||minute||(newView.steps!=old.steps&&uint32_t(millis()-lastPublish)>=5000)){
  peripherals.steps=newView;saveStepJournal(epoch);lastPublish=millis();
  if((nav.state().page==mite::Page::Steps&&(!stepRuntime.backgroundRunning()||change||minute||immediate))||newView.stopRequired){dirty=true;nav.reconcile(state,peripherals);}
 }
}
void stepPauseBackground(){if(stepRuntime.backgroundRunning()){if(!stepRuntime.stop())sleep.inhibit("BMA-stop-unverified");stepSync(sleep.epoch(),true);}}
void stepStop(){stepSchedule.off();saveStepSchedule();if(!stepRuntime.stop())sleep.inhibit("BMA-stop-unverified");stepSync(sleep.epoch(),true);}
bool stepBackgroundAllowed(){
 return enabled&&!renderFault&&!panel.fault()&&!patternMode&&sleep.timeValid()&&
    (!state.batteryBarsKnown?(sleep.usbConnected()||stepSchedule.permitsUnknown()):state.batteryBars>0)
#ifdef WATCHY_HEALTH_RUNTIME
    &&!healthRuntime.awakeRequired()
#endif
#ifdef WATCHY_WIFI_RUNTIME
    &&!wifiOwner.awakeRequired()
#endif
 ;
}
void stepBackgroundTick(uint64_t epoch){
 if(!stepSchedule.enabled())return;
 if(stepRuntime.unsafe()||stepRuntime.failed()){
   stepSchedule.off();saveStepSchedule();stepSync(epoch,true);
   Serial.println("STEP BG OFF: sensor/read/restore fault");return;
 }
 if(!stepBackgroundAllowed()){
   stepPauseBackground();return; // do not write sensor or disable deep sleep on uncertain power
 }
 if(stepRuntime.running()||!stepSchedule.due(epoch))return;
 // Use existing idle, acknowledged minute-frame window; the bounded 8s burst
 // may extend this existing awake period, but adds no wake sources/timers.
 if(!stepSafe()||nav.state().page!=mite::Page::Home)return;
 stepSchedule.attempted(epoch);saveStepSchedule();
 if(!stepRuntime.start(epoch,stepSchedule.continuous()?0u:8000u,true)){
   stepSchedule.off();saveStepSchedule();Serial.println("STEP BG OFF: start failed");
 }
 stepSync(epoch,true);
}
void stepConfigure(StepMode mode){
 if(mode==StepMode::Off){stepStop();dirty=true;stepStatus();return;}
 if(stepRuntime.experimental()){Serial.println("STEP BG rejected: experimental algorithm is manual-only; select LEGACY and validate again");return;}
 if(stepRuntime.running()&&!stepRuntime.backgroundRunning()) {Serial.println("STEP BG rejected: finish manual experiment first");return;}
 if(!stepSafe()||!stepSchedule.choose(mode,stepRuntime.manualVerified()||stepSchedule.enabled(),sleep.epoch())){
   Serial.println("STEP BG rejected: first perform successful physical 60s STEP experiment and confirm normal stop");return;
 }
 stepPauseBackground();saveStepSchedule();stepSync(sleep.epoch(),true);dirty=true;stepStatus();
 if(stepSchedule.permitsUnknown())Serial.println("STEP BG: explicitly permit unknown battery only for bounded low-duty bursts; known empty always blocked");
 if(mode==StepMode::Continuous)Serial.println("STEP CONT: deep sleep deliberately blocked while counting; substantial energy cost");
}
void stepStart(){
 if(!stepSafe()||!stepRuntime.start(sleep.epoch()))Serial.println("STEP START rejected: healthy acknowledged screen, synchronized clock, BMA422 ID and raw register setup required");
 else Serial.println("STEP experiment started: 60s, 25Hz, not all-day count");
 stepSync(sleep.epoch(),true);stepStatus();
}
void status(){''')
    edit('  sleep.status();','  sleep.status();\n  stepStatus();')
    # Existing intent dispatch is exclusive to this action; use exact marker and
    # let the health overlay extend its if-chain later.
    edit('  if(a.intent!=mite::Intent::None)Serial.println("intent locked");','''  if(a.intent==mite::Intent::StartSteps)stepStart();
  else if(a.intent==mite::Intent::StopSteps)stepStop();
  else if(a.intent!=mite::Intent::None)Serial.println("intent locked");
  if(stepRuntime.running()&&!stepRuntime.backgroundRunning()&&nav.state().page!=mite::Page::Steps)stepStop();''')
    edit('void commandLine(const char* b){','''void commandLine(const char* b){
  if(!strcmp(b,"STEP STATUS")){stepStatus();return;}
  if(!strcmp(b,"STEP HW PROBE")){
    // Local USB command only, never automatic on boot/minute wake. Require
    // ordinary software schedule off and both sensor owners idle.
    if(!boardOK()||!sleep.usbConnected()||!stepSafe()||stepSchedule.enabled()||stepRuntime.awakeRequired()){
      Serial.println("STEP HW rejected: require local USB, healthy idle screen, STEP BG OFF");return;
    }
    const auto h=stepRuntime.hardwareProbe();
    Serial.printf("STEP HW state=%u family_addr=0x%02x family_id=0x%02x exact_model=unknown snapshot=%d internal=0x%02x count_valid=0\\n",
       unsigned(h.state),unsigned(h.address),unsigned(h.id),h.snapshotObserved,unsigned(h.internal));
    if(h.snapshotObserved)Serial.printf("STEP HW REG pwr_conf=0x%02x pwr_ctrl=0x%02x accel_conf=0x%02x accel_range=0x%02x sensor_time_raw=%lu\\n",
       unsigned(h.powerConfig),unsigned(h.powerControl),unsigned(h.accelConfig),unsigned(h.accelRange),(unsigned long)h.sensorTime);
    if(h.rawObserved)Serial.printf("STEP HW RAW first=%lu second=%lu unverified_not_credited=1\\n",(unsigned long)h.rawFirst,(unsigned long)h.rawSecond);
    else Serial.println("STEP HW RAW unavailable; no valid hardware step count");
    return;
  }
  if(!strcmp(b,"STEP PROBE")){
    if(stepSafe()&&!stepRuntime.awakeRequired()){ const bool ok=stepRuntime.probe(); Serial.printf("STEP ID probe=%d addr=0x%02x\\n",ok,unsigned(stepRuntime.addr())); }
    else Serial.println("STEP PROBE rejected");return;
  }
  if(!strcmp(b,"STEP ALGO")){Serial.printf("STEP ALGO %s volatile_until_reset\\n",stepRuntime.experimental()?"PROMINENCE":"LEGACY");return;}
  if(!strcmp(b,"STEP ALGO LEGACY")||!strcmp(b,"STEP ALGO PROMINENCE")){
    if(!boardOK()||!sleep.usbConnected()||!stepSafe()||stepSchedule.enabled()||!stepRuntime.selectExperimental(!strcmp(b,"STEP ALGO PROMINENCE")))Serial.println("STEP ALGO rejected: require healthy USB idle, STEP BG OFF");
    else Serial.printf("STEP ALGO %s selected; experimental is manual-only; legacy requires new validation\\n",stepRuntime.experimental()?"PROMINENCE":"LEGACY");return;
  }
  if(!strcmp(b,"STEP BG OFF")){stepConfigure(StepMode::Off);return;}
  if(!strcmp(b,"STEP BG 1")){stepConfigure(StepMode::Every1);return;}
  if(!strcmp(b,"STEP BG 5")){stepConfigure(StepMode::Every5);return;}
  if(!strcmp(b,"STEP BG 15")){stepConfigure(StepMode::Every15);return;}
  if(!strcmp(b,"STEP BG 5 UNKNOWN")){stepConfigure(StepMode::Every5Unknown);return;}
  if(!strcmp(b,"STEP BG 15 UNKNOWN")){stepConfigure(StepMode::Every15Unknown);return;}
  if(!strcmp(b,"STEP BG CONT")){stepConfigure(StepMode::Continuous);return;}
  if(!strcmp(b,"STEP ON")){stepStart();return;}
  if(!strcmp(b,"STEP OFF")){stepStop();return;}''')
    edit('  action(sleep.pollKeys());','''  action(sleep.pollKeys());
  if(stepRuntime.running()&&(!enabled||renderFault||panel.fault()||patternMode))stepStop();
  stepRuntime.tick(epoch,millis());stepSync(epoch);
  stepBackgroundTick(epoch);
  static bool stepFaultReported=false;
  if(stepRuntime.unsafe()&&!stepFaultReported){stepFaultReported=true;sleep.inhibit("BMA-stop-unverified");}''')
    # Add condition after any radio overlays; settings refresh wrapper unaffected.
    edit('const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()',
         'const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()&&!stepRuntime.awakeRequired()')
    edit('if(panel.prepareSleep())sleep.trySleep(panel.readyForSleep(),idle,displayedEpoch);','if(stepRuntime.preSleep()&&panel.prepareSleep())sleep.trySleep(panel.readyForSleep(),idle,displayedEpoch);')
    edit('if(!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||!panel.prepareSleep())',
         'if(!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())')
    edit('  lab::restoreBattery();' ,'  lab::restoreBattery();\n  lab::restoreSteps();')
    path.write_text(s)
