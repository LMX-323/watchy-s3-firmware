"""Check the hardware entry uses only its existing minute publication and UI path."""
from pathlib import Path
import sys
stage=Path(sys.argv[1]);s=(stage/'Zhiyu/Zhiyu.ino').read_text()
assert s.count('publishHealthHistory(')==2
assert 'publishHealthHistory(sleep.timeValid()?epoch:0,ppgSchedule.journal().resultEpoch,ppgSchedule.interval(),healthMinuteSample);' in s
assert s.index('healthMinuteSample=ppgSchedule.latest(epoch)')<s.index('publishHealthHistory(sleep.timeValid()?epoch:0')
assert 'if(lab::boardOK())lab::restoreHealthHistory();' in s
assert '(void)healthConfigure(ppgSchedule.interval()?0:15);' in s
assert 'if(nav.state().page==mite::Page::Health&&(mask==4||mask==8)' not in s
h=s[s.index('RTC_NOINIT_ATTR healthhist::Journal'):s.index('ppgbg::Sample healthMinuteSample')]
for banned in ('SD_MMC','nvs_','SPIFFS','Serial.','esp_sleep','delay(', 'millis(', 'healthRuntime.start'):
 assert banned not in h,banned
assert 'rtcHealthHistory.magic=0;' in h and 'rtcHealthHistory.magic=j.magic;' in h
print('PASS stage history single existing minute publication, retained CRC, true reset/clock and no sensor/TF/NVS/wake/USB actions')
