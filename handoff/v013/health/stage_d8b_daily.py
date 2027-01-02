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
    return ' -DWATCHY_PPG_D8B_LITE=1'

def patch_entry(path):
    # Run last, after media/history/native-step/time and render overlays.
    path=Path(path)
    s=path.read_text(encoding='utf-8')
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('D8B daily anchor drift: '+a[:100])
        s=s.replace(a,b)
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
