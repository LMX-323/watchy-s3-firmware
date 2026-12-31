"""Install standalone recorder onto an already staged v013 daily tree.
Usage: python stage_audio_record.py PATH_TO_STAGE_ROOT
Call before music stage; neither source/main nor physical equipment touched.
"""
from pathlib import Path
import shutil,sys
def replace(s,a,b):
 if s.count(a)!=1: raise RuntimeError("audio anchor count "+str(s.count(a))+": "+a[:100])
 return s.replace(a,b)
def install(root):
 root=Path(root);base=Path(__file__).resolve().parent
 dst=root/'Zhiyu'
 for n in ('audio_bus.hpp','recorder.hpp','recorder_arduino.hpp'):shutil.copy2(base/n,dst/n)
 path=dst/'Zhiyu.ino';s=path.read_text(encoding='utf8')
 s=replace(s,'#include "step_schedule.hpp"','#include "step_schedule.hpp"\n#include "recorder_arduino.hpp"')
 s=replace(s,'SensorI2c sensorBus;','SensorI2c sensorBus;\nwatchy_audio::Lease watchyAudioLease;\nwatchy_audio::ArduinoRecordBackend recorderBackend(sensorBus);\nwatchy_audio::Recorder<watchy_audio::ArduinoRecordBackend> recorder(recorderBackend,watchyAudioLease);\nuint32_t recorderPrepareFrame=0,recorderPrepareNav=0;')
 # Guard sensor starts/schedules. Cannot begin recording if background sensor schedules enabled.
 s=replace(s,'bool stepSafe(){return !weatherBusy()','bool stepSafe(){return watchyAudioLease.owner()==watchy_audio::Owner::None&&!weatherBusy()')
 s=replace(s,'bool healthAllowed(){\n  return !weatherBusy()','bool healthAllowed(){\n  return watchyAudioLease.owner()==watchy_audio::Owner::None&&!weatherBusy()')
 s=replace(s,'bool batteryIdle(){\n  return !weatherBusy()','bool batteryIdle(){\n  return watchyAudioLease.owner()==watchy_audio::Owner::None&&!weatherBusy()')
 # Record view communicates actual capture state and completed preparation frame.
 s=replace(s,'void action(uint8_t mask){',r'''bool recorderSafe(){
  return enabled&&!renderFault&&!panel.fault()&&!patternMode&&
    !healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&!stepRuntime.unsafe()&&
    !stepSchedule.enabled()&&!ppgSchedule.interval()&&
    state.batteryBarsKnown&&state.batteryBars>0
#ifdef WATCHY_BLE_RUNTIME
    &&!bleOwner.awakeRequired()
#endif
#ifdef WATCHY_WIFI_RUNTIME
    &&!wifiOwner.awakeRequired()
#endif
    ;
}
void recorderSync(){
  using namespace watchy_audio;
  auto& a=peripherals.audio;auto v=a;const auto& r=recorder.status();
  // Music owns its own view, never expose as recording.
  if(watchyAudioLease.owner()==Owner::Music)return;
  v.phase=!WATCHY_RECORDER_VERIFIED?mite::AudioPhase::Disabled:
    recorder.active()?mite::AudioPhase::Recording:r.stopUnverified?mite::AudioPhase::Stopping:
    r.state==watchy_audio::State::Complete?mite::AudioPhase::Complete:
    r.state==watchy_audio::State::Fault?mite::AudioPhase::Fault:mite::AudioPhase::Idle;
  v.reason=!WATCHY_RECORDER_VERIFIED?mite::AudioReason::NotVerified:
    r.end==End::NoSpace?mite::AudioReason::NoSpace:
    r.end==End::Unsafe?mite::AudioReason::RecoveryRequired:
    r.end==End::Io?mite::AudioReason::IoError:
    r.end==End::Timeout?mite::AudioReason::Timeout:
    !state.batteryBarsKnown||!state.batteryBars?mite::AudioReason::LowBattery:mite::AudioReason::None;
  v.captureActive=recorder.active();v.playbackActive=false;
  v.elapsedKnown=v.captureActive;v.elapsedMs=recorder.elapsed(millis());
  v.partPending=r.partial;v.saveConfirmed=r.state==watchy_audio::State::Complete;
  v.recordStartAllowed=WATCHY_RECORDER_VERIFIED&&recorderSafe()&&!recorder.inhibitsSleep()&&!r.partial;
  v.indicatorReady=!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&
    completedRevision==drawnRevision&&recorderPrepareFrame==drawnRevision&&
    recorderPrepareNav==nav.state().recordArmRevision&&nav.state().recordArmed&&
    nav.state().page==mite::Page::Record;
  v.indicatorRevision=v.indicatorReady?recorderPrepareNav:0;
  const bool redraw=v.phase!=a.phase||v.captureActive!=a.captureActive||
    v.reason!=a.reason||v.partPending!=a.partPending||v.saveConfirmed!=a.saveConfirmed||
    v.recordStartAllowed!=a.recordStartAllowed||v.elapsedMs/5000u!=a.elapsedMs/5000u;
  a=v;if(redraw&&nav.state().page==mite::Page::Record)dirty=true;
  if(r.stopUnverified)sleep.inhibit("recorder-stop-unverified");
}
void action(uint8_t mask){''')
 s=replace(s,'  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);',r'''  recorderSync();
  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);
  if(a.intent==mite::Intent::PrepareRecord){dirty=true;recorderPrepareFrame=0;return;}
  if(a.intent==mite::Intent::CancelRecordPreparation){recorderPrepareFrame=0;dirty=true;return;}
  if(a.intent==mite::Intent::StartRecord){
    const bool ready=peripherals.audio.indicatorReady&&!dirty&&!panel.busy()&&!pendingPartial;
    (void)recorder.start(millis(),WATCHY_RECORDER_VERIFIED,mask==1,ready,recorderSafe());
    recorderPrepareFrame=0;recorderSync();nav.reconcile(state,peripherals);dirty=true;return;
  }
  if(a.intent==mite::Intent::StopAudio&&watchyAudioLease.owner()==watchy_audio::Owner::Recorder){
    recorder.stop();recorderSync();nav.reconcile(state,peripherals);dirty=true;return;
  }''')
 s=replace(s,'void tick(){\n  powerObserve();','void tick(){\n  recorder.tick(millis(),recorderSafe());recorderSync();\n  powerObserve();')
 s=replace(s,'healthRuntime.frameSubmitted();++drawnRevision;',r'''healthRuntime.frameSubmitted();++drawnRevision;
        if(nav.state().page==mite::Page::Record&&nav.state().recordArmed&&!nav.state().recordSubmitting){
          recorderPrepareFrame=drawnRevision;recorderPrepareNav=nav.state().recordArmRevision;
        }
        ''')
 s=replace(s,'void commandLine(const char* b){','void commandLine(const char* b){\n  if(recorder.inhibitsSleep()&&strcmp(b,"STATUS")){Serial.println("recording: command blocked; use physical stop");return;}')
 # prevent sleep or software restart while lease held.
 s=replace(s,'if(sleep.wantsSleep(idle,displayedEpoch)){','if(!recorder.inhibitsSleep()&&watchyAudioLease.owner()==watchy_audio::Owner::None&&sleep.wantsSleep(idle,displayedEpoch)){')
 s=replace(s,'if(healthRuntime.awakeRequired()||!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())','if(watchyAudioLease.owner()!=watchy_audio::Owner::None||healthRuntime.awakeRequired()||!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())')
 path.write_text(s,encoding='utf8',newline='\n')
 # Existing presentation incorrectly mandated a pre-existing read-only mounted card;
 # physical confirmation is specifically what authorizes mounting and exclusive creation.
 nav=root/'dep_src/ui/mite_inspired/navigation.cpp'
 n=nav.read_text(encoding='utf8')
 n=replace(n,'(a.phase==AudioPhase::Idle||a.phase==AudioPhase::Complete)&&p.storage.mount==Mount::ReadOnly;', '(a.phase==AudioPhase::Idle||a.phase==AudioPhase::Complete);')
 nav.write_text(n,encoding='utf8',newline='\n')
 renderer=root/'dep_src/ui/mite_inspired/mite_renderer.cpp'
 n=renderer.read_text(encoding='utf8')
 n=replace(n,'(a.phase==AudioPhase::Idle||a.phase==AudioPhase::Complete)&&p.storage.mount==Mount::ReadOnly;}','(a.phase==AudioPhase::Idle||a.phase==AudioPhase::Complete);}')
 renderer.write_text(n,encoding='utf8',newline='\n')
if __name__=='__main__':install(sys.argv[1])
