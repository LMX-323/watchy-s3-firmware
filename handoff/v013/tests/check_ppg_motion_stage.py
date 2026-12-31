#!/usr/bin/env python3
"""Check the actual generated sketch, with and without health."""
from pathlib import Path
import sys
s = (Path(sys.argv[1])/'Zhiyu/Zhiyu.ino').read_text()
d = (Path(sys.argv[2])/'Zhiyu/Zhiyu.ino').read_text()
a=s.index('healthBackgroundTick(epoch);')
b=s.index('panel.tick();',a)
c=s.index('healthRuntime.frameAllowed(millis())',b)
e=s.index('else if(panel.request(frame.data,forceFull,edges,refreshView())){',c)
f=s.index('healthRuntime.frameSubmitted();',e)
assert a<b<c<e<f
assert s.count('healthRuntime.frameAllowed(millis())')==1
assert s.count('healthRuntime.frameSubmitted();')==1
assert s.count('healthRuntime.cancel(millis())')>=2
assert 'PPG MOT ' in s and 'PPG TIME ' in s
for line in ('PPG STABILITY ', 'PPG DRIFT ', 'PPG SEG '):
    assert s.count(line)==1 and line not in d
p=(Path(sys.argv[1])/'Zhiyu/ppg_runtime.hpp').read_text()
q=(Path(sys.argv[1])/'Zhiyu/ppg_quality.hpp').read_text()
assert 'if(manual_&&window_.count()==ppg::WristWindow::ProvisionalSamples)' in p
assert 'diag_.settleRestarts||uint32_t(now-start_)>=10000' in p
assert '++diag_.settleRestarts;clearWindow(ppg::WindowBreak::Settling)' in p
assert 'ProvisionalShort:ppg::TimingDetail::ProvisionalLong' in p
assert 'if(dt<9400||dt>10600)' in p
assert 'Samples=500,ProvisionalSamples=200' in q and 'std::abs(a.slope)*n/a.avg>0.06' in q
assert 'd.fullDriftMask' in q and 'd.halfDriftMask' in q
assert '仅心率 R--' in (Path(sys.argv[1])/'dep_src/ui/mite_theme_zh/adapter.cpp').read_text()
assert 'healthRuntime.frameAllowed' not in d and 'healthRuntime.frameSubmitted' not in d
assert '#define WATCHY_HEALTH_RUNTIME' not in d
assert 'WATCHY_HEALTH_RUNTIME' not in (Path(sys.argv[2])/'include_flags.txt').read_text()
print('PASS actual combined entry service, ACK/request ordering, cancel path, aggregate USB diagnostics and default isolation')
