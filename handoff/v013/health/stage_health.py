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
    edit(ui,'    uint16_t bpm=0;','    uint16_t bpm=0,ratioMilli=0;')
    zh=work/'dep_src/ui/mite_theme_zh/adapter.cpp'
    edit(zh,'}else center(h.phase==HealthPhase::Result&&!ox?"血氧未验证":status,100,141,sm);',
         '''}else if(h.phase==HealthPhase::Result&&!ox&&h.ratioMilli){
  std::snprintf(b,sizeof b,"血氧未验证 R=%u.%03u",unsigned(h.ratioMilli/1000),unsigned(h.ratioMilli%1000));
  center(b,100,141,sm);
 }else center(h.phase==HealthPhase::Result&&!ox?"血氧未验证":status,100,141,sm);''')
    return '-I'+str(target/'src')+' -DWATCHY_HEALTH_RUNTIME=1'

def patch_entry(path):
    # Run after steps overlay, since health shares StepRuntime for physical motion.
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit('health entry drift: '+a[:100])
        text=text.replace(a,b)
    edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "ppg_runtime.hpp"')
    # Steps overlay supplies SensorI2c and StepRuntime declarations.
    if 'StepRuntime stepRuntime(sensorBus,&rtcStepPower);' not in text:raise SystemExit('Health requires actual steps runtime and shared bus')
    edit('StepRuntime stepRuntime(sensorBus,&rtcStepPower);','''StepRuntime stepRuntime(sensorBus,&rtcStepPower);
RTC_NOINIT_ATTR PpgRetained rtcPpg;
PpgRuntime<SensorI2c,StepRuntime> healthRuntime(sensorBus,stepRuntime,rtcPpg);''')
    edit('void action(uint8_t mask){','''bool healthPowerSafe(){
  // ADC absolute capacity is not calibrated; known empty battery is blocked.
  // Unknown is permitted only for one bounded manually-triggered session.
  return sleep.usbConnected()||!state.batteryBarsKnown||state.batteryBars>0;
}
bool healthAllowed(){
  return enabled&&!renderFault&&!panel.fault()&&!patternMode&&healthPowerSafe()&&!stepRuntime.running()&&!stepRuntime.unsafe()
#ifdef WATCHY_BLE_RUNTIME
      &&!bleOwner.awakeRequired()
#endif
#ifdef WATCHY_WIFI_RUNTIME
      &&!wifiOwner.awakeRequired()
#endif
      ;
}
bool healthViewChanged(const mite::HealthView& a,const mite::HealthView& b){
  return a.phase!=b.phase||a.signal!=b.signal||a.progressPct/25!=b.progressPct/25||
    a.manualStartAllowed!=b.manualStartAllowed||a.sampleFresh!=b.sampleFresh||
    a.heartRateValid!=b.heartRateValid||a.spo2Valid!=b.spo2Valid||a.stopRequired!=b.stopRequired||
    a.bpm!=b.bpm||a.spo2Pct!=b.spo2Pct||a.ratioMilli!=b.ratioMilli;
}
void syncHealth(){
  healthRuntime.availability(healthAllowed());
  const auto& v=healthRuntime.view();
  const bool changed=healthViewChanged(peripherals.health,v);
  peripherals.health=v;
  if(changed){
    nav.reconcile(state,peripherals);
    if(nav.state().page==mite::Page::Health||nav.state().page==mite::Page::Home)dirty=true;
  }
}
void action(uint8_t mask){''')
    # Must see already-patched step intents. Append before common intent locked message
    # in a separate if (steps may have intercepted its own intents).
    anchor='  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);'
    edit(anchor,anchor+'''
  if(a.intent==mite::Intent::StartPpg){
    // Only a physical key press, on the completed visible health screen.
    if(!dirty&&!panel.busy()&&drawnRevision&&completedRevision==drawnRevision&&healthAllowed())
      (void)healthRuntime.start(millis(),true);
    syncHealth();dirty=true;return;
  }
  if(a.intent==mite::Intent::CancelPpg){
    healthRuntime.cancel(millis());syncHealth();dirty=true;return;
  }''')
    # Poll only in the existing awake loop; no new task/timer or wake sources.
    edit('  stepRuntime.tick(epoch,millis());stepSync(epoch);','''  stepRuntime.tick(epoch,millis());stepSync(epoch);
  if(healthRuntime.active()&&(patternMode||renderFault||panel.fault()||nav.state().page!=mite::Page::Health))healthRuntime.cancel(millis());
  healthRuntime.poll(millis(),healthAllowed());syncHealth();''')
    anchor='const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()'
    edit(anchor,anchor+'&&!healthRuntime.awakeRequired()')
    # Prevent USB RESTART while exposed (batteryIdle is also the safe restart gate).
    edit('bool batteryIdle(){\n  return enabled', 'bool batteryIdle(){\n  return !healthRuntime.awakeRequired()&&enabled')
    edit('if(!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())',
         'if(healthRuntime.awakeRequired()||!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())')
    edit('  else if(!strcmp(b,"BAT RAW")){','''  else if(!strcmp(b,"HEALTH OFF")){healthRuntime.cancel(millis());syncHealth();}
  else if(!strcmp(b,"BAT RAW")){''')
    edit('  sleep.status();','''  sleep.status();
  const auto& hv=healthRuntime.view();
  Serial.printf("PPG phase=%u progress=%u fault=%u awake=%d shutdown_required=%d\\n",unsigned(hv.phase),unsigned(hv.progressPct),
    unsigned(healthRuntime.failure()),healthRuntime.awakeRequired(),hv.stopRequired);''')
    edit('bool stepSafe(){return enabled', 'bool stepSafe(){return !healthRuntime.awakeRequired()&&enabled')
    edit('  lab::restoreSteps();','  lab::restoreSteps();\n  if(lab::boardOK())lab::healthRuntime.recover(millis());')
    path.write_text(text)
