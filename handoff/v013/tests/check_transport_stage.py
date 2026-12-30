"""Verify volatile USB transport profile gates in actual staged sketch."""
from pathlib import Path
import sys
s=(Path(sys.argv[1])/'Zhiyu/Zhiyu.ino').read_text()
assert 'bool speedRevertPending=false;' in s
assert 'if(!sleep.usbConnected()||speedRevertPending||!enabled||renderFault||panel.fault()||' in s
assert 'panel.busy()||dirty||pendingPartial||!drawnRevision||completedRevision!=drawnRevision' in s
assert 'panel.configureTransfer(fast,sparse)' in s
assert 'if((panel.fastProfile()||panel.sparseProfile())&&!sleep.usbConnected())speedRevertPending=true;' in s
assert s.index('panel.tick();')<s.index('if(speedRevertPending&&!panel.busy()&&!panel.fault()&&!renderFault)')<s.index('panel.request(frame.data,forceFull,edges,refreshView())')
assert 'panel.configureTransfer(false,false)' in s
assert 'speedRevertPending=false;settingsConfirm.cancel();dirty=forceFull=true;' in s
assert 'nextDraw=esp_timer_get_time()+(wasBusy?150000:0);' in s
assert 'delay(panel.fastProfile()&&panel.streaming()&&panel.lastTrace().spiHz==400000?1:5)' in s
assert 'D67 transport spi_hz=' in s and 'D67 physical_key mask=' in s
print('PASS USB-only profile gate, latched detach rollback after ACK, bounded streaming cadence and no-op wait.')
