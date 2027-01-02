"""Verify sole step estimator and manual PPG selector guards in actual stage."""
from pathlib import Path
import sys
root=Path(sys.argv[1]); s=(root/'Zhiyu/Zhiyu.ino').read_text()
step=(root/'Zhiyu/step_runtime.hpp').read_text()
ppg=(root/'Zhiyu/ppg_runtime.hpp').read_text()
assert s.count('Serial.println("STEP ALGO PROMINENCE fixed")')==1
assert s.count('if(!strncmp(b,"STEP ALGO ",10))')==1
assert 'STEP ALGO rejected: only PROMINENCE is available; no selection' in s
assert 'STEP ALGO LEGACY' not in s and 'STEP ALGO PROMINENCE")' not in s
assert 'algorithm=PROMINENCE' in s
assert 'selectExperimental' not in s and 'selectExperimental' not in step
assert 'stepRuntime.experimental()' not in s and 'experimentCount_' not in step
assert 'stepSchedule.choose(mode,stepRuntime.manualVerified()||stepSchedule.enabled(),sleep.epoch())' in s
assert 'running_&&!background_&&validSamples_>=80&&!failed_' in step
assert 'if(ok&&prove&&!motion_)manualVerified_=true;' in step
assert 'StepJournalMagic=0x53544532u' in step and 'j.magic==StepJournalMagic' in step
schedule=(root/'Zhiyu/step_schedule.hpp').read_text()
assert 'StepScheduleMagic=0x53534232u' in schedule and 'j.magic!=StepScheduleMagic' in schedule
assert 'aos_step_detect_init_profile' not in (root/'Zhiyu/aos_step_detect.c').read_text()
assert 'if(!bg)nextManualAdc=ppg::AdcChoice::Auto;' in s
assert 'if(healthManualActive&&v.ratioMilli)ppgSchedule.verifyManual' in s and 'if(healthBackgroundActive)ppgSchedule.accept' in s
assert '(!manual&&adc!=ppg::AdcChoice::Auto)' in ppg
# Both sensor paths still share original owner and no new wake path.
assert s.count('SensorI2c sensorBus;')==1
assert 'esp_sleep_enable_' not in s
print('PASS sole prominence estimator, read-only algorithm status, fresh manual proof / versioned journals, ADC one-shot, manual R proof, wrist-only optional-R cache, shared bus and no new wake')
