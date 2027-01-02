#!/usr/bin/env python3
"""Check the shipping profile's generated files, not experimental hardware."""
from pathlib import Path
import sys
p = Path(sys.argv[1]); sketch = p / 'Zhiyu'
flags = (p / 'include_flags.txt').read_text().split()
required = ('BLE_RUNTIME','WIFI_RUNTIME','STEPS_RUNTIME','HEALTH_RUNTIME','WEATHER_RUNTIME','MUSIC_RUNTIME','INFO_UI','DISPLAY_SETTINGS','PPG_D8B_LITE')
for name in required:
    assert f'-DWATCHY_{name}=1' in flags, name
for name in ('PPG_CAPTURE','PPG_BATCH','PPG_NIGHT','BAT_FULL_VERIFIED','BAT_FULL_PLATFORM_VERIFIED','MUSIC_HW_VERIFIED','RECORDER_VERIFIED','TIMING_MOTOR_VERIFIED'):
    assert not any(f.startswith(f'-DWATCHY_{name}') for f in flags), name
assert not any(p.name.startswith(('batch_entry','night_entry','full_entry','trend_entry')) for p in sketch.rglob('*'))
assert '#define WATCHY_MUSIC_HW_VERIFIED 0' in (sketch/'music_runtime.hpp').read_text()
assert '#define WATCHY_RECORDER_VERIFIED 0' in (sketch/'recorder_arduino.hpp').read_text()
assert (p/'link_flags.txt').read_text() == (p/'wifi_link_flags.txt').read_text()
assert len((p/'link_flags.txt').read_text().split('--wrap='))-1 == 8
assert (sketch/'d8b_lite/student_pipeline.hpp').is_file()
assert (sketch/'ppg_d8b_acquisition.hpp').is_file()
print('PASS daily profile, raw-capture and test-mode exclusion, default audio interlocks, all eight NVS wrappers')
