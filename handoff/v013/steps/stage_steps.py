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
    edit(src/'ui/mite_inspired/mite_ui.hpp','    uint32_t steps=0;','    uint32_t steps=0;\n    bool partialOnly=false; // bounded observation; never show as an all-day count on face')
    edit(src/'ui/mite_theme_stockface/home.cpp',' return s.stepsValid&&s.stepsFresh',' return !s.partialOnly&&s.stepsValid&&s.stepsFresh')
    edit(src/'ui/mite_theme_zh/adapter.cpp','s.stepRunning?"计步中":"步"','s.stepRunning?"计步中":s.partialOnly?"实验步数":"步"')
    return ' -DWATCHY_STEPS_RUNTIME=1'

def patch_entry(path:Path):
    s=path.read_text()
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('steps entry drift: '+a[:95])
        s=s.replace(a,b)
    edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "step_runtime.hpp"')
    globals='''RTC_NOINIT_ATTR StepJournal rtcSteps;
RTC_NOINIT_ATTR StepPowerJournal rtcStepPower;
StepRuntime stepRuntime(sensorBus,&rtcStepPower);'''
    if 'SensorI2c sensorBus;' in s:
        edit('SensorI2c sensorBus;','SensorI2c sensorBus;\n'+globals)
    else:edit('SleepRuntime sleep;','SleepRuntime sleep;\nSensorI2c sensorBus;\n'+globals)
    edit('void status(){','''void saveStepJournal(uint64_t epoch){
 const auto j=stepRuntime.journal(epoch);
 rtcSteps.magic=0;rtcSteps.day=j.day;rtcSteps.count=j.count;rtcSteps.stamp=j.stamp;rtcSteps.checksum=j.checksum;rtcSteps.magic=j.magic;
}
void restoreSteps(){
 const auto reset=esp_reset_reason();
 const bool retained=reset==ESP_RST_DEEPSLEEP||reset==ESP_RST_SW||reset==ESP_RST_INT_WDT||reset==ESP_RST_TASK_WDT||reset==ESP_RST_WDT;
 // Board partition/capacity gating must pass before any sensor I/O.
 if(!boardOK())return;
 if(!stepRuntime.recoverPower(retained))sleep.inhibit("BMA-restore-unverified");
 const auto now=sleep.epoch();stepRuntime.restore(rtcSteps,retained&&sleep.timeValid(),now);
 peripherals.steps=stepRuntime.view();saveStepJournal(now);
}
void stepStatus(){
 Serial.printf("STEP scope=bounded-60s-not-all-day addr=0x%02x running=%d valid=%d count=%lu stop_unverified=%d\\n",unsigned(stepRuntime.addr()),stepRuntime.running(),stepRuntime.known(),(unsigned long)stepRuntime.count(),stepRuntime.unsafe());
}
bool stepSafe(){return enabled&&!renderFault&&!panel.fault()&&!panel.busy()&&!dirty&&!pendingPartial&&!patternMode&&drawnRevision&&completedRevision==drawnRevision;}
void stepSync(uint64_t epoch,bool immediate=false){
 const auto newView=stepRuntime.view();const auto old=peripherals.steps;
 const bool change=newView.phase!=old.phase||newView.stepsValid!=old.stepsValid||newView.stepRunning!=old.stepRunning||newView.stopRequired!=old.stopRequired;
 static uint32_t lastPublish=0;
 if(change||immediate||(newView.steps!=old.steps&&uint32_t(millis()-lastPublish)>=5000)){
  peripherals.steps=newView;saveStepJournal(epoch);lastPublish=millis();
  if(nav.state().page==mite::Page::Steps||newView.stopRequired){dirty=true;nav.reconcile(state,peripherals);}
 }
}
void stepStop(){if(!stepRuntime.stop())sleep.inhibit("BMA-stop-unverified");stepSync(sleep.epoch(),true);}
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
  if(stepRuntime.running()&&nav.state().page!=mite::Page::Steps)stepStop();''')
    edit('void commandLine(const char* b){','''void commandLine(const char* b){
  if(!strcmp(b,"STEP STATUS")){stepStatus();return;}
  if(!strcmp(b,"STEP PROBE")){
    if(stepSafe()&&!stepRuntime.awakeRequired()){ const bool ok=stepRuntime.probe(); Serial.printf("STEP ID probe=%d addr=0x%02x\\n",ok,unsigned(stepRuntime.addr())); }
    else Serial.println("STEP PROBE rejected");return;
  }
  if(!strcmp(b,"STEP ON")){stepStart();return;}
  if(!strcmp(b,"STEP OFF")){stepStop();return;}''')
    edit('  action(sleep.pollKeys());','''  action(sleep.pollKeys());
  if(stepRuntime.running()&&(!enabled||renderFault||panel.fault()||patternMode))stepStop();
  stepRuntime.tick(epoch,millis());stepSync(epoch);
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
