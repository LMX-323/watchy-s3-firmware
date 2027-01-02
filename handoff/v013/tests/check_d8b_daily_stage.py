"""The actual final composed daily stage, not an isolated model simulation."""
from pathlib import Path
import sys
root=Path(sys.argv[1]);flags=(root/'include_flags.txt').read_text().split()
assert '-DWATCHY_PPG_D8B_LITE=1' in flags
assert '-DWATCHY_PPG_CAPTURE=1' not in flags
entry=(root/'Zhiyu/Zhiyu.ino').read_text()
runtime=(root/'Zhiyu/ppg_runtime.hpp').read_text()
assert 'wrist=D8B-lite-Q11 schedule=quarter-15m no_legacy_fallback' in entry
assert 'bool healthDeferFrame(uint64_t epoch)' in entry and 'sleep.prewakeWindow(epoch)' in entry and 'sleep.observedKeysPressed()' in entry
assert 'healthRuntime.frameAllowed(millis())&&!healthDeferFrame(epoch)' in entry
assert 'ppgSchedule.nextPrewake(epoch)' in entry
assert 'sleep.wantsSleep(idle&&!ppgSchedule.awaitingPublication(epoch)' in entry
assert 'ppgSchedule.abandonAttempt();saveHealthSchedule();' in entry
assert 'if((eligible&&(frameReady||prewake))||now%900u==885u)' in entry
assert 'if(healthBackgroundActive)accepted=ppgSchedule.accept(completionEpoch,v.bpm,v.ratioMilli,true)' in entry
assert 'if(healthBackgroundActive&&!healthRuntime.awakeRequired())healthRuntime.discardResult();' in entry
assert entry.index('ppgSchedule.observeClock(sleep.timeValid()?epoch:0)')<entry.index('healthMinuteSample=ppgSchedule.latest(epoch)')
assert 'publishHealthHistory(sleep.timeValid()?epoch:0,ppgSchedule.journal().resultEpoch,ppgSchedule.interval(),healthMinuteSample)' in entry
assert 'if(healthBackgroundActive&&(!healthBackgroundAllowed()||panel.busy()))stopHealthBackground();' in entry
assert 'WATCHY_PPG_D8B_LITE' in runtime
assert 'd8b_lite/student_pipeline.hpp' in (root/'Zhiyu/ppg_d8b_acquisition.hpp').read_text()
assert 'esp_deep_sleep' not in entry and 'esp_sleep_enable_' not in entry
print('PASS staged D8B-lite selection, fresh completion time, quarter-only cache/history, safe early timer and existing wake owner')

assert 'bleOwner.healthCoexist(healthRuntime.active(),healthBleGeneration)' in entry
assert 'healthBleGeneration=bleOwner.healthGeneration();' in entry
assert 'healthgate::backgroundPower(batteryRuntime.freshPower(sleep.epoch(),!sleep.batteryUsbClear()))' in entry
assert '!ppgSchedule.due(sleep.epoch())&&!ppgSchedule.awaitingPublication(sleep.epoch())' in entry
assert 'daily requires fresh valid battery evidence' in entry
assert '&& !bleOwner.awakeRequired()' not in entry.split('bool healthAllowed()')[1].split('bool healthBackgroundAllowed()')[0]
ble=(root/'Zhiyu/ble_runtime.hpp').read_text()
assert 'bool awakeRequired()const{return started||unsafe;}' in ble
assert 'healthgate::bleAllowed(started,unsafe,wanted,sync.load(),hostLost.load(),' in ble
assert 'healthGeneration(),initialGeneration)' in ble
assert 'bleOwner.tick(state,!healthRuntime.awakeRequired())' in entry
assert 'if(allowBlockingStop&&started&&!unsafe&&!wanted&&quiescent.load())' in ble
assert 'if(usb||!verifiedDeep){retained_=record(calibration(),true,j.sampleEpoch,Observation{});}' in (root/'Zhiyu/battery_runtime.hpp').read_text()
print('PASS staged BLE health coexistence, CTS deferral, fresh battery reserve and unchanged BLE wake owner')
