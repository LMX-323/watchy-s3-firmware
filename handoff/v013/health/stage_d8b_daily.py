"""Daily-only D8B-lite source/quarter scheduler overlay; no diagnostic fallback."""
from pathlib import Path
import shutil

def install(target):
    source=Path(__file__).resolve().parent
    target=Path(target)
    for folder,files in (
        ('d8b_lite',('raw_window_lite.hpp','motion_lite.hpp','prepared_features_lite.hpp',
                    'event_density_lite.hpp','student_pipeline.hpp')),
        ('daily_d8b',('bandpass.hpp',)),
    ):
        out=target/folder
        out.mkdir()
        for f in files:
            shutil.copy2(source/folder/f,out/f)
    shutil.copy2(source/'health_coexist.hpp',target/'health_coexist.hpp')
    ble=target/'ble_runtime.hpp'
    b=ble.read_text(encoding='utf-8')
    anchor='  bool awakeRequired()const{return started||unsafe;}'
    assert b.count(anchor)==1
    b=b.replace(anchor,anchor+"""
  // Separate BLE transport coexistence from its existing wake/power owner.
  // A normal ANCS burst during acquisition does not invalidate an already
  // authenticated link; real transport loss or a pending stop always does.
  bool healthCoexist(bool continuing,uint32_t initialGeneration=0)const{
    return lab::healthgate::bleAllowed(started,unsafe,wanted,sync.load(),hostLost.load(),
      view_.ready,view_.trusted,view_.challenge,view_.fault,stopRequest.pending(),
      notificationLink.fresh(view_.linkGeneration),hostIdle.load(),continuing,
      healthGeneration(),initialGeneration);
  }
  uint32_t healthGeneration()const{return started?view_.linkGeneration:0;}
""")
    b=b.replace('#pragma once','#pragma once\n#include "health_coexist.hpp"',1)
    # Controller shutdown can wait for its host task: defer that blocking
    # lifecycle work until the optical owner has stopped/read back. Link
    # loss still immediately invalidates the PPG session on the app tick.
    for old,new in (
        ('bool tick(watchy::State& state){','bool tick(watchy::State& state,bool allowBlockingStop=true){'),
        ('if(started&&!unsafe&&!wanted&&quiescent.load()){','if(allowBlockingStop&&started&&!unsafe&&!wanted&&quiescent.load()){'),
    ):
        assert b.count(old)==1
        b=b.replace(old,new)
    ble.write_text(b,encoding='utf-8')
    rt=target/'battery_runtime.hpp'
    b=rt.read_text(encoding='utf-8')
    anchor='  const Journal& journal()const{return retained_;}'
    assert b.count(anchor)==1
    b=b.replace(anchor,anchor+"""
  // The active ADC journal, not UI bars, is the source of fresh power evidence.
  Observation freshPower(uint64_t epoch,bool usbGuard)const{
    return active_?cached(retained_,calibration(),true,epoch,usbGuard):Observation{};
  }
""")
    # Warm reset may retain the sampling deadline, not authorization to reuse
    # the old battery measurement. Only a verified deep wake or current poll
    # may contribute admission evidence.
    anchor='if(usb){retained_=record(calibration(),true,j.sampleEpoch,Observation{});}'
    assert b.count(anchor)==1
    b=b.replace(anchor,'if(usb||!verifiedDeep){retained_=record(calibration(),true,j.sampleEpoch,Observation{});}')
    rt.write_text(b,encoding='utf-8')
    return ' -DWATCHY_PPG_D8B_LITE=1'

def patch_entry(path):
    # Run last, after media/history/native-step/time and render overlays.
    path=Path(path)
    s=path.read_text(encoding='utf-8')
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('D8B daily anchor drift: '+a[:100])
        s=s.replace(a,b)
    edit('bool healthPowerSafe(){\n  return sleep.usbConnected()||!state.batteryBarsKnown||state.batteryBars>0;',
         """uint32_t healthBleGeneration=0;
bool healthPowerSafe(){
  return sleep.usbConnected()||healthgate::manualPower(state.batteryBarsKnown,state.batteryBars,state.batteryEstimateKnown,state.batteryEstimatePct,state.batteryEstimateSaturated);""")
    edit('      &&!bleOwner.awakeRequired()\n#endif\n#ifdef WATCHY_WIFI_RUNTIME\n      &&!wifiOwner.awakeRequired()\n#endif\n      ;\n}\nbool healthBackgroundAllowed()',
         """      &&bleOwner.healthCoexist(healthRuntime.active(),healthBleGeneration)
#endif
#ifdef WATCHY_WIFI_RUNTIME
      &&!wifiOwner.awakeRequired()
#endif
      ;
}
bool healthBackgroundAllowed()""")
    edit('ppgSchedule.batteryAllowed(!sleep.batteryUsbClear(),state.batteryBarsKnown,state.batteryBars)',
         'healthgate::backgroundPower(batteryRuntime.freshPower(sleep.epoch(),!sleep.batteryUsbClear()))')
    edit('  const bool ok=healthRuntime.start(millis(),true,!bg,adc,bg?ppg::Purpose::WristBackground:ppg::Purpose::Finger);',
         """#ifdef WATCHY_BLE_RUNTIME
  healthBleGeneration=bleOwner.healthGeneration();
  // Avoid launching a new CTS transaction while PPG owns the sampling window.
  bleOwner.setPhoneTimeAllowed(false);
#endif
  const bool ok=healthRuntime.start(millis(),true,!bg,adc,bg?ppg::Purpose::WristBackground:ppg::Purpose::Finger);""")
    edit('if(bleOwner.tick(state)){dirty=true;nav.reconcile(state,peripherals);}',
         'if(bleOwner.tick(state,!healthRuntime.awakeRequired())){dirty=true;nav.reconcile(state,peripherals);}')
    edit('timingOwner.event()==timing::Event::None&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired();',
         'timingOwner.event()==timing::Event::None&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&!ppgSchedule.due(sleep.epoch())&&!ppgSchedule.awaitingPublication(sleep.epoch());')
    edit('else Serial.println("HEALTH BG configured; ordinary minute wakes only");',
         'else Serial.println("HEALTH BG configured; quarter prewake, fresh battery reserve required");')
    edit('if(ppgSchedule.setAllowUnknownBattery(on)){saveHealthSchedule();Serial.println("HEALTH BG unknown battery override updated");}',
         'if(!on&&ppgSchedule.setAllowUnknownBattery(false)){saveHealthSchedule();Serial.println("HEALTH BG unknown battery override cleared");}')
    edit('else Serial.println("HEALTH BG unknown battery override rejected: verified manual and 15/30min interval required");',
         'else Serial.println("HEALTH BG unknown battery override rejected: daily requires fresh valid battery evidence");')
    edit('sleep.timeValid()&&!holdActive()&&nav.state().page==mite::Page::Home&&',
         'sleep.timeValid()&&!sleep.keysAwaiting()&&!sleep.menuBackChord()&&!holdActive()&&nav.state().page==mite::Page::Home&&')
    edit('void saveHealthSchedule(){','''bool healthDeferFrame(uint64_t epoch){
  // Only a verified timer prewake can defer the initial Home frame. No user,
  // privacy erase, USB, resource/safety or clock fault can be hidden by it.
  return sleep.prewakeWindow(epoch)&&sleep.timeValid()&&
    !healthInteraction&&!sleep.observedKeysPressed()&&!sleep.menuBackChord()&&!sleep.usbConnected()&&!holdActive()&&!facePicker.busy()&&
    !renderFault&&!panel.fault()&&!healthRuntime.view().stopRequired&&
    nav.state().page==mite::Page::Home&&!patternMode
#ifdef WATCHY_BLE_RUNTIME
    &&!privateFrames.erasePending()
#endif
    ;
}
uint64_t healthEarlyWake(uint64_t epoch){
  // Existing sleep gate still owns panel ACK, keys, USB, wall-clock and
  // retained record checks; only the single normal timer target may shift.
  return healthBackgroundAllowed()&&!healthRuntime.awakeRequired()?
         ppgSchedule.nextPrewake(epoch):0;
}
void saveHealthSchedule(){''')
    edit('  const uint64_t minute=sleep.timeValid()?epoch/60u:UINT64_MAX;\n  if(minute!=healthPublishedMinute){\n    healthPublishedMinute=minute;ppgSchedule.observeClock(sleep.timeValid()?epoch:0);',
         '''  // Observe each loop: a quarter appointment uses seconds, not minute
  // catch-up. A rollback invalidates the active/pending result immediately.
  const bool clockOk=ppgSchedule.observeClock(sleep.timeValid()?epoch:0);
  if(!clockOk){healthMinuteSample={};if(healthBackgroundActive)stopHealthBackground();}
  const uint64_t minute=sleep.timeValid()?epoch/60u:UINT64_MAX;
  if(minute!=healthPublishedMinute){
    healthPublishedMinute=minute;''')
    edit('healthRuntime.cancel(millis());healthBackgroundActive=false;syncHealth();',
         'healthRuntime.cancel(millis());healthBackgroundActive=false;ppgSchedule.abandonAttempt();saveHealthSchedule();syncHealth();')
    edit('  if(healthBackgroundActive&&!healthBackgroundAllowed())stopHealthBackground();',
         '  if(healthBackgroundActive&&(!healthBackgroundAllowed()||panel.busy()))stopHealthBackground();')
    edit('    const auto& v=healthRuntime.view();\n    if(!healthRuntime.awakeRequired()',
         '    const auto& v=healthRuntime.view();\n    const uint64_t completionEpoch=sleep.epoch();bool accepted=false;\n    if(!healthRuntime.awakeRequired()')
    edit('if(healthManualActive&&v.ratioMilli)ppgSchedule.verifyManual(epoch,v.bpm,v.ratioMilli,true);',
         'if(healthManualActive&&v.ratioMilli)ppgSchedule.verifyManual(completionEpoch,v.bpm,v.ratioMilli,true);')
    edit('if(healthBackgroundActive)ppgSchedule.accept(epoch,v.bpm,v.ratioMilli,true);\n      saveHealthSchedule();\n    }',
         'if(healthBackgroundActive)accepted=ppgSchedule.accept(completionEpoch,v.bpm,v.ratioMilli,true);\n    }\n    if(healthBackgroundActive&&!accepted)ppgSchedule.abandonAttempt();\n    saveHealthSchedule();')
    edit('    healthBackgroundActive=healthManualActive=false;\n  }\n  if(ppgSchedule.due(epoch)){',
         '''    // The runtime's just-measured value must not leak to Health or
    // another face before scheduled publication; the pending copy is owned
    // exclusively by Schedule and visible only after the aligned quarter.
    if(healthBackgroundActive&&!healthRuntime.awakeRequired())healthRuntime.discardResult();
    healthBackgroundActive=healthManualActive=false;
  }
  if(ppgSchedule.due(sleep.epoch())){''')
    edit('    // Wait for the normal minute\'s frame ACK, but if resource/battery conditions\n    // fail consume this slot now. No retry, no new wake source.',
         '''    // A verified early timer boot still has the previous minute on the
    // glass and deliberately has not submitted another frame. If already
    // awake normally, require the current acknowledged Home frame instead.
    // Consume a denied appointment once; never retry/catch up.''')
    edit('    const bool frameReady=!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision&&displayedEpoch/60u==epoch/60u;\n    if(!eligible||frameReady){\n      ppgSchedule.claim(epoch);saveHealthSchedule();\n      if(eligible&&frameReady)beginHealthMeasurement(true);\n    }',
         '''    const uint64_t now=sleep.epoch();
    const bool frameReady=!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision&&displayedEpoch/60u==now/60u;
    const bool prewake=healthDeferFrame(now)&&!panel.busy();
    // A fresh timer boot may be inside its ordinary key-release debounce.
    // Wait only inside the authorized five-second start window, not a retry.
    if((eligible&&(frameReady||prewake))||now%900u==885u){
      const bool claimed=ppgSchedule.claim(now);saveHealthSchedule();
      if(claimed&&(!eligible||!(frameReady||prewake)||!beginHealthMeasurement(true))){
        ppgSchedule.abandonAttempt();saveHealthSchedule();
      }
    }''')
    edit('&&healthRuntime.frameAllowed(millis())){','&&healthRuntime.frameAllowed(millis())&&!healthDeferFrame(epoch)){')
    edit('if(!panel.busy()&&pendingPartial){','if(!panel.busy()&&pendingPartial&&!healthRuntime.active()){')
    edit('sleep.wantsSleep(idle,displayedEpoch)','sleep.wantsSleep(idle&&!ppgSchedule.awaitingPublication(epoch),displayedEpoch,healthEarlyWake(epoch))')
    edit('sleep.trySleep(panel.readyForSleep(),idle,displayedEpoch,powerBeforeSleep);',
         'sleep.trySleep(panel.readyForSleep(),idle&&!ppgSchedule.awaitingPublication(sleep.epoch()),displayedEpoch,powerBeforeSleep,healthEarlyWake(sleep.epoch()));')
    edit('Serial.println("PPG ALGORITHM wrist=legacy-bounded D8b_candidate_not_activated");',
         'Serial.println("PPG ALGORITHM wrist=D8B-lite-Q11 schedule=quarter-15m no_legacy_fallback");\n  Serial.printf("PPG D8B reason=%u aligned=%u measured_sps=%.3f prewake=%d awaiting_publication=%d\\n",unsigned(pd.d8bReason),unsigned(pd.d8bAligned),double(pd.d8bMeasuredHz),sleep.prewakeRestored(),ppgSchedule.awaitingPublication(sleep.epoch()));')
    path.write_text(s,encoding='utf-8')
