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
once('ppgSchedule.batteryAllowed(!sleep.batteryUsbClear(),state.batteryBarsKnown,state.batteryBars)')
assert once('stepRuntime.tick(epoch,millis());stepSync(epoch);')<once('healthBackgroundTick(epoch);')<once('stepBackgroundTick(epoch);')
assert once('(void)sleep.batteryUsbClear(); // observe RX before input drains available bytes')<once('  input();')
assert 'if(stepRuntime.running()&&stepRuntime.backgroundRunning())stepPauseBackground();' in s
assert 'if(stepRuntime.running()||stepRuntime.unsafe()||!healthAllowed())return false;' in s
assert 'bool stepSafe(){return !weatherBusy()&&!healthRuntime.awakeRequired()' in s
assert 'bool healthAllowed(){\n  return !weatherBusy()' in s
assert 'RESTART rejected: weather worker active' in s
assert 'stepRuntime.awakeRequired()||!panel.prepareSleep()' in s
assert '!weatherBusy()&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()' in s
assert 'stepRuntime.preSleep()&&panel.prepareSleep()' in s
assert 'if(lab::boardOK()){lab::healthRuntime.recover(millis());lab::restoreHealthSchedule();}' in s
assert 'weatherRuntime.tick(wifiOwner.connected()' in s
weather=s[s.index('if(weatherRuntime.tick('):s.index(',epoch,weatherCache))saveWeather();')]
assert '!stepRuntime.awakeRequired()' in weather and '!healthRuntime.awakeRequired()' in weather
assert 'dirty=' not in weather
for path in root.joinpath('Zhiyu').glob('*.hpp'):
    if path.name!='sleep_runtime.hpp':
        x=path.read_text();assert 'esp_sleep_enable_' not in x and 'esp_deep_sleep_' not in x,path
assert 'esp_sleep_enable_' not in s and 'esp_deep_sleep_' not in s
assert sleep.count('esp_sleep_enable_timer_wakeup(')==1
assert sleep.count('esp_sleep_enable_ext1_wakeup_io(')==1
assert sleep.count('esp_deep_sleep_try_to_start()')==1
assert (root/'link_flags.txt').read_bytes()==(root/'wifi_link_flags.txt').read_bytes()
print('PASS staged single motion bus, stable USB PPG gate, scheduler order/lease, weather deferral, stop and restart/deep guards, existing wake owner and linker flags')
