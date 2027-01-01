#!/usr/bin/env python3
"""Verify diagnostic-only offline command and finite sleep veto in actual staged entry."""
from pathlib import Path
import sys
d,full,default=map(Path,sys.argv[1:])
def read(root,path):return (root/path).read_text()
s=read(d,"Zhiyu/Zhiyu.ino")
for root in (full,default):
    n=read(root,"Zhiyu/Zhiyu.ino")
    assert "PPG CAP ARM OFFLINE" not in n and "capture().sleepBlocked()" not in n
assert s.count('cap.armOffline(l,now,usb,idle&&!ppgSchedule.interval()&&!stepSchedule.enabled()&&healthAllowed())')==1
assert 'if(healthRuntime.active())return;' in s
command=s.split("void ppgCaptureCommand",1)[1].split("void action",1)[0]
assert "beginHealthMeasurement" not in command and "motionStart" not in command
assert 'cap.beginMotionExport(now,usb,idle)' in command and 'cap.motionRow(index,r,now,usb,idle)' in command
assert "PPGCAP MOTMETA" in s and "PPGCAP MOTROW" in s
assert 'if(cap.arm(l,now,usb,idle&&!ppgSchedule.interval()&&!stepSchedule.enabled()&&healthAllowed()))' in command
assert "if(healthRuntime.capture().offline()&&(ppgSchedule.interval()||stepSchedule.enabled()||stepRuntime.running()))" in s
assert s.index("healthRuntime.captureService(millis(),sleep.usbConnected());",s.index("void tick()"))<s.index("input();",s.index("void tick()"))
assert s.count("if(healthRuntime.capture().offline())healthRuntime.captureService(millis(),sleep.usbConnected());")==1
assert s.index("healthRuntime.poll(millis(),healthBackgroundActive?healthBackgroundAllowed():healthAllowed());")<s.index("if(healthRuntime.capture().offline())healthRuntime.captureService")
picker="pickerKey(physicalMask);" in s
assert s.count("sleep.trySleep(")==1 and s.count("capture().sleepBlocked()")==1+int(picker)
if picker:assert "&&!healthRuntime.capture().sleepBlocked()" in s[s.index("bool pickerAllowed()"):s.index("void pickerEvent(")]
assert s.index("const bool idle="+("!facePicker.busy()&&" if picker else "")+"!healthRuntime.capture().sleepBlocked()")<s.index("sleep.wantsSleep(idle,displayedEpoch)")<s.index("sleep.trySleep(")
# Original restart behavior, preference and battery/health guards unchanged.
assert 'healthRuntime.awakeRequired()||!enabled||renderFault||panel.fault()||panel.busy()||dirty||pendingPartial||patternMode||stepRuntime.awakeRequired()||!panel.prepareSleep())' in s
p=read(d,"Zhiyu/ppg_runtime.hpp")
h=read(d,"Zhiyu/ppg_capture.hpp")
assert p.count("motion_.motionRead(")==1 and "if(capture_.offline())capture_.addMotion(now,readMotion,mv,at,x,y,z)" in p
assert "MotionCapacity=512" in h and "if(sample==lastMotion_)" in h and "if(sample<lastMotion_)" in h
assert "LimitMs=20000" in p and "LedCurrent=0x26" in p and "capture_.finish(now,done,m)" in p
assert "ArmMs=60000,ExportMs=180000,RecordingLeaseMs=20500" in h
assert "if(!shutdown){clear();return;}" in h
assert not any(t in h for t in ("Serial.","RTC_","nvs_","WiFi","esp_sleep"))
print("PASS diagnostic-only offline command, explicit physical start, unchanged USB capture/export, schedules off, sole deep sleep idle veto, post-terminal detached observation and original restart/stop/wake guards")
