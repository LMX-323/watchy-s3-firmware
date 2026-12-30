"""Verify both manually selected sensor experiments in the actual production stage."""
from pathlib import Path
import sys
root=Path(sys.argv[1]); s=(root/'Zhiyu/Zhiyu.ino').read_text()
step=(root/'Zhiyu/step_runtime.hpp').read_text()
ppg=(root/'Zhiyu/ppg_runtime.hpp').read_text()
assert s.count('if(!strcmp(b,"STEP ALGO LEGACY")||!strcmp(b,"STEP ALGO PROMINENCE"))')==1
assert 'if(stepRuntime.experimental()){Serial.println("STEP BG rejected: experimental algorithm is manual-only;' in s
assert 'stepSchedule.enabled()||!stepRuntime.selectExperimental' in s
assert 'background&&experimental()' in step
assert '!background_&&!experimental()' in step
assert 'experimentCount_=0;experimentValid_=false;' in step
assert 'StepJournal j{0x53544550u,day_,count_' in step
assert 'return experimental()?experimentCount_:count_;' in step
assert 'if(!bg)nextManualAdc=ppg::AdcChoice::Auto;' in s
assert 'v.ratioMilli&&healthRuntime.diagnostics().adcChoice==ppg::AdcChoice::Auto' in s
assert '(!manual&&adc!=ppg::AdcChoice::Auto)' in ppg
# Both experiments still share original owner and no new wake path.
assert s.count('SensorI2c sensorBus;')==1
assert 'esp_sleep_enable_' not in s
print('PASS both actual staged experimental sensor guards: RAM-only step result, legacy RTC untouched, manual-only profile/no background authorization, ADC one-shot, R-required automatic cache, shared bus and no new wake')
