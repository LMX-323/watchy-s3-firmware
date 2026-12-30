#!/usr/bin/env python3
"""Check actual staged entry, not merely source patch; no device action."""
from pathlib import Path
import sys
normal,dflt,full=map(Path,sys.argv[1:4])
assert 'rtcBatLog' not in (normal/'Zhiyu/Zhiyu.ino').read_text()
assert 'batLogTick(' not in (normal/'Zhiyu/Zhiyu.ino').read_text()
for root in (dflt,full):
 s=(root/'Zhiyu/Zhiyu.ino').read_text();sleep=(root/'Zhiyu/sleep_runtime.hpp').read_text()
 for a in ('RTC_NOINIT_ATTR batlog::Journal rtcBatLog;','batteryLog.checkpoint(seq);','lab::restoreBatLog();','batLogTick(epoch);','batteryLog.preventSleep()','batteryLog.stop(batlog::End::User,sleep.epoch());','batteryRuntime.logRead([]{return sleep.batteryUsbClear()&&batteryLogLoadOK()&&batteryIdle();},sample)','BATLOG_CSV_BEGIN','BATLOG_CSV_END','owner_mask,profile,interval_min'):
  assert a in s,a
 assert s.index('sleep.batteryUsbClear(); // observe RX')<s.index('  input();')<s.index('  batLogTick(epoch);')
 # Logger only current existing loop/RTC; no independent sleep or flash commands.
 a=s.index('bool batteryLogLoadOK(){');b=s.index('void commandLine',a);own=s[a:b]
 assert 'sleep.enabled()' in own and 'batteryRuntime.active()' in own and 'nav.state().page!=mite::Page::Home' in own
 assert 'sleep.setEnabled(' not in own and 'panel.request(' not in own and 'esp_sleep_' not in own
 assert sleep.count('esp_sleep_enable_timer_wakeup(')==1
 assert sleep.count('esp_deep_sleep_try_to_start()')==1
 if root==full:
  assert 'stepSchedule.enabled()' in own and 'ppgSchedule.interval()' in own
  assert (root/'link_flags.txt').read_bytes()==(root/'wifi_link_flags.txt').read_bytes()
print('PASS normal no logger runtime, both diagnostic staged profiles, physical cancel, RTC checkpoint, local USB, single sleep owner, all optional guards')
