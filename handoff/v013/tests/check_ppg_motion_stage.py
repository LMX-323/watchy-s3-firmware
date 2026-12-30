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
assert 'healthRuntime.frameAllowed' not in d and 'healthRuntime.frameSubmitted' not in d
assert '#define WATCHY_HEALTH_RUNTIME' not in d
assert 'WATCHY_HEALTH_RUNTIME' not in (Path(sys.argv[2])/'include_flags.txt').read_text()
print('PASS actual combined entry service, ACK/request ordering, cancel path, aggregate USB diagnostics and default isolation')
