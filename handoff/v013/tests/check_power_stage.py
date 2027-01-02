#!/usr/bin/env python3
"""Verify actual staged entry inserts observational power hooks only."""
import sys
from pathlib import Path
root=Path(sys.argv[1]);s=(root/'Zhiyu/Zhiyu.ino').read_text();flags=(root/'include_flags.txt').read_text()
if '-DWATCHY_PPG_D8B_LITE=1' in flags.split():
    assert s.count('sleep.trySleep(panel.readyForSleep(),idle&&!ppgSchedule.awaitingPublication(sleep.epoch()),displayedEpoch,powerBeforeSleep,healthEarlyWake(sleep.epoch()));')==1
else:
    assert s.count('sleep.trySleep(panel.readyForSleep(),idle,displayedEpoch,powerBeforeSleep);')==1
if 'timing::Runtime timingOwner;' in s:
    assert 'lab::sleep.begin();\n  lab::restoreTiming();\n  lab::restorePower();' in s
else: assert 'lab::sleep.begin();\n  lab::restorePower();' in s
if 'watchy_audio::Lease watchyAudioLease;' in s:
    assert 'void tick(){\n  recorder.tick(millis(),recorderSafe());recorderSync();\n  powerObserve();' in s
else: assert 'void tick(){\n  powerObserve();' in s
assert any('powerObserve();\n'+x in s for x in ('  if(!sleep.keysAwaiting()&&bleOwner.idlePoll()','  if(!facePicker.busy()&&!sleep.keysAwaiting()&&bleOwner.idlePoll()','  delay(panel.fastProfile()&&panel.streaming()','  delay(5);'))
assert 'if(!strcmp(b,"PWR STATUS"))' in s and 'if(!strcmp(b,"PWR RESET"))' in s and 'BAT CAL CHECK' in s
body=s.split('void powerBeforeSleep(uint32_t seq){',1)[1].split('void powerStatus(){',1)[0]
for forbidden in ('Serial.', 'Wire.', 'pinMode(', 'digitalWrite(', 'delay(', 'esp_sleep_', 'nvs_'):
 assert forbidden not in body,forbidden
assert 'rtcPowerLedger.magic=0' in body and 'rtcPowerLedger.magic=j.magic' in body
assert 'if(sleep.usbConnected())powerStatus();' in s
assert 'batteryRuntime.poll(millis(),epoch,[]{return sleep.batteryUsbClear();},observed)' in s
if 'WATCHY_STEPS_RUNTIME' in flags: assert 'stepRuntime.preSleep()&&panel.prepareSleep()' in s
if 'WATCHY_HEALTH_RUNTIME' in flags: assert '!healthRuntime.awakeRequired()' in s
print('PASS power entry/read-only commands/RTC hook/USB/idle-stop guard; no added wake/IO in callback')
