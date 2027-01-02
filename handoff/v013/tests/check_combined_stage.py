#!/usr/bin/env python3
"""Static guard/order regression against actual stage_v013.py output, not physical timing proof."""
from pathlib import Path
import sys
root=Path(sys.argv[1]); s=(root/'Zhiyu/Zhiyu.ino').read_text(); sleep=(root/'Zhiyu/sleep_runtime.hpp').read_text()
def once(fragment):
    assert s.count(fragment)==1,fragment
    return s.index(fragment)
# One physical bus, RTC recovery and explicit quiescence gates. Existing
# sleep path remains the only owner of both ESP wake source operations.
once('SensorI2c sensorBus;')
once('StepRuntime stepRuntime(sensorBus,&rtcStepPower);')
once('PpgRuntime<SensorI2c,StepRuntime> healthRuntime(sensorBus,stepRuntime,rtcPpg);')
if '-DWATCHY_PPG_D8B_LITE=1' in (root/'include_flags.txt').read_text():
    once('healthgate::backgroundPower(batteryRuntime.freshPower(sleep.epoch(),!sleep.batteryUsbClear()))')
else:
    once('ppgSchedule.batteryAllowed(!sleep.batteryUsbClear(),state.batteryBarsKnown,state.batteryBars)')
assert once('stepRuntime.tick(epoch,millis());stepSync(epoch);')<once('healthBackgroundTick(epoch);')<once('stepBackgroundTick(epoch);')
assert once('(void)sleep.batteryUsbClear(); // observe RX before input drains available bytes')<once('  input();')
assert 'if(stepRuntime.running()&&stepRuntime.backgroundRunning())stepPauseBackground();' in s
assert 'if(stepRuntime.running()||stepRuntime.unsafe()||!healthAllowed())return false;' in s
if 'watchy_audio::Lease watchyAudioLease;' in s:
    assert 'bool stepSafe(){return watchyAudioLease.owner()==watchy_audio::Owner::None&&!weatherBusy()&&!healthRuntime.awakeRequired()' in s
    assert 'bool healthAllowed(){\n  return watchyAudioLease.owner()==watchy_audio::Owner::None&&!weatherBusy()' in s
else:
    assert 'bool stepSafe(){return !weatherBusy()&&!healthRuntime.awakeRequired()' in s
    assert 'bool healthAllowed(){\n  return !weatherBusy()' in s
assert 'RESTART rejected: weather owner active' in s
assert 'stepRuntime.awakeRequired()||!panel.prepareSleep()' in s
assert '!weatherBusy()&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()' in s
assert 'stepRuntime.preSleep()&&panel.prepareSleep()' in s
assert 'if(lab::boardOK()){lab::healthRuntime.recover(millis());lab::restoreHealthSchedule();}' in s
assert 'weatherRuntime.tick(' not in s and 'WeatherRuntime weatherRuntime' not in s and '#include "weather_runtime.hpp"' not in s
assert 'constexpr bool weatherBusy(){return false;}' in s
assert 'WEATHER REJECTED: iPhone ANCS source only' in s
assert 'weatherUsb(' not in s and 'weatherCache.put(' not in s
assert once('shortcutStore.put(weatherPacket,epoch,weatherCache)')>once('bleOwner.takeShortcut(weatherPacket)')
assert 'if(shortcutUiWeatherReady&&!weatherReady)shortcutStore.clearWeather();' in s and 'if(shortcutUiPrivateReady&&!privateReady)shortcutStore.clearPrivate();' in s
for path in root.joinpath('Zhiyu').glob('*.hpp'):
    if path.name!='sleep_runtime.hpp':
        x=path.read_text();assert 'esp_sleep_enable_' not in x and 'esp_deep_sleep_' not in x,path
assert 'esp_sleep_enable_' not in s and 'esp_deep_sleep_' not in s
assert sleep.count('esp_sleep_enable_timer_wakeup(')==1
assert sleep.count('esp_sleep_enable_ext1_wakeup_io(')==1
assert sleep.count('esp_deep_sleep_try_to_start()')==1
assert (root/'link_flags.txt').read_bytes()==(root/'wifi_link_flags.txt').read_bytes()
# Hardware observation is a one-shot USB command only. No boot or minute
# task uses this path; no count is authorized by the raw register word.
hstart=once('if(!strcmp(b,"STEP HW PROBE"))')
hend=once('if(!strcmp(b,"STEP PROBE"))')
hw=s[hstart:hend]
assert 'boardOK()' in hw and 'sleep.usbConnected()' in hw and 'stepSafe()' in hw
assert 'stepSchedule.enabled()' in hw and 'stepRuntime.awakeRequired()' in hw
assert once('stepRuntime.hardwareProbe()')>hstart and s.index('stepRuntime.hardwareProbe()')<hend
assert 'count_valid=0' in hw and 'unverified_not_credited=1' in hw
assert 'stepRuntime.start(' not in hw and 'stepConfigure(' not in hw
assert 'bus.write(' not in (root/'Zhiyu/bma_hw_probe.hpp').read_text()
print('PASS BMA hardware probe USB/owner/schedule guards, raw count never credited, no automatic invocation')

print('PASS staged single motion bus, stable USB PPG gate, scheduler order/lease, iPhone-only weather (no worker/USB injection), stop and restart/deep guards, existing wake owner and linker flags')
