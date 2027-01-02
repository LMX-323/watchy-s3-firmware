"""Verify the actual combined staged entry, not the real sensor."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
s=(root/'Zhiyu/Zhiyu.ino').read_text()
p=(root/'Zhiyu/ppg_runtime.hpp').read_text()
for needle in ('healthRuntime.start(millis(),true,!bg,adc,bg?ppg::Purpose::WristBackground:ppg::Purpose::Finger)',
               'if(!bg)nextManualAdc=ppg::AdcChoice::Auto',
               'healthRuntime.diagnostics().adcChoice==ppg::AdcChoice::Auto',
               'if(!healthRuntime.awakeRequired()&&v.sampleFresh&&v.heartRateValid&&healthRuntime.diagnostics().adcChoice==ppg::AdcChoice::Auto){',
               'if(a.intent==mite::Intent::StartPpg)',
               'beginHealthMeasurement(false)',
               'beginHealthMeasurement(true)'):
    assert s.count(needle)==1,needle
a=s.index('else if(!strcmp(b,"HEALTH ADC AUTO")')
b=s.index('else if(!strcmp(b,"HEALTH BG UNKNOWN ON")')
command=s[a:b]
assert 'sleep.usbConnected()' in command and 'ppgSchedule.interval()' in command
assert 'healthRuntime.awakeRequired()' in command and 'stepRuntime.awakeRequired()' in command
assert 'healthRuntime.start(' not in command and 'beginHealthMeasurement(' not in command
assert 'LimitMs=20000' in p and 'LedCurrent=0x26' in p and 'AdcDefault=0x43,AdcHighGain=0x23' in p
assert 'if(!maxStop())' in p and 'motion_.motionStop()' in p
assert 'pending_.ratioValid||wristEstimator()' in p
assert 'estimate(diag_.quality,diag_.detail,weak,irMotionQuiet_)' in p
assert 'if(optical.valid&&lowMotion_.independent(optical.bpm,false))' in p
assert ('if(healthBackgroundActive)ppgSchedule.accept' in s or 'if(healthBackgroundActive)accepted=ppgSchedule.accept' in s) and 'if(healthManualActive&&v.ratioMilli)ppgSchedule.verifyManual' in s
assert s.count('v.spo2ReferencePct=spo2ref::referencePercentMilli(v.ratioMilli)')==2
assert 'esp_sleep_enable_' not in p and 'esp_deep_sleep_' not in p
print('PASS staged actual manual-only weak/IR/ADC, no USB start, independent optical R for wrist, non-medical reference and cache guard, 20s/LED/stop invariants')
