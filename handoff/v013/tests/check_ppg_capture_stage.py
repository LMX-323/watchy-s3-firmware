#!/usr/bin/env python3
"""Guard the generated source and diagnostic-only stage flags."""
from pathlib import Path
import sys
diagnostic,full,default=map(Path,sys.argv[1:])
def read(root,relative):
    return (root/relative).read_text()
flags=read(diagnostic,"include_flags.txt")
assert "WATCHY_PPG_CAPTURE=1" in flags and "WATCHY_HEALTH_RUNTIME=1" in flags
for root in (full,default):
    assert "WATCHY_PPG_CAPTURE" not in read(root,"include_flags.txt")
s=read(diagnostic,"Zhiyu/Zhiyu.ino")
p=read(diagnostic,"Zhiyu/ppg_runtime.hpp")
h=read(diagnostic,"Zhiyu/ppg_capture.hpp")
assert s.count('if(!strncmp(b,"PPG CAP ",8)){ppgCaptureCommand(b);return;}')==1
assert s.index("healthRuntime.captureService(millis(),sleep.usbConnected());",s.index("void tick()"))<s.index("input();",s.index("void tick()"))
arm=s.split("void ppgCaptureCommand",1)[1].split("void action",1)[0]
assert "if(healthRuntime.active())return;" in arm
assert "cap.arm(l,now,usb,idle&&!ppgSchedule.interval()&&!stepSchedule.enabled()&&healthAllowed())" in arm
assert "cap.beginExport(now,usb,idle)" in arm and "cap.row(index,r,now,usb,idle)" in arm
assert "beginHealthMeasurement" not in arm and "motionStart" not in arm
assert p.index("capturePairs(0,first)")<p.index("if(n>first)")<p.index("capture_.complete(traceIndex[j])")<p.index("if(!steady||flush)")
assert p.index("window_.add(red,ir)")<p.index("capture_.admitted")
assert "if(!shutdown){clear();return;}" in h and "Capacity=1024" in h
assert not any(t in h for t in ("Serial.","RTC_","nvs_","WiFi","TF","esp_sleep"))
assert "capture_.finish(now,done,m)" in p
assert "uint32_t(now-start_)>=LimitMs" in p and "LimitMs=20000" in p
print("PASS diagnostic-only flag, arm/start separation, pre-reject FIFO capture, verified terminal export, observed detach clear and no added persistence/wake")
