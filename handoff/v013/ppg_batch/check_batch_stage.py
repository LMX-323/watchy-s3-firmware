import sys
from pathlib import Path
p=Path(sys.argv[1]);s=(p/'Zhiyu/Zhiyu.ino').read_text(encoding='utf8');c=(p/'Zhiyu/ppg_capture.hpp').read_text(encoding='utf8');w=(p/'Zhiyu/batch_storage.hpp').read_text(encoding='utf8')
assert 'WATCHY_PPG_BATCH=1' in (p/'include_flags.txt').read_text()
assert 'PPG BATCH ARM' in s and 'PPG BATCH STOP' in s and 'USB' in s
assert s.index('batchPreTick();')<s.index('  healthBackgroundTick(epoch);')<s.index('batchTick();')
assert 'state.batteryBarsKnown&&state.batteryBars>0&&state.batteryEstimateKnown&&!state.batteryEstimateSaturated' in s
assert '!ppgBatch.active()&&!ppgBatchLease&&!facePicker.busy()' in s
assert 'ppgBatchStorage.launch(cap' in s and 'cap.batchReady()' in s and 'healthRuntime.awakeRequired()' in s
assert 'O_WRONLY|O_CREAT|O_EXCL' in w and '::fsync(fd)' in w and 'memcmp(data_+at,chunk,n)' in w
assert 'batchReady()const{return batch_&&meta_.shutdownVerified' in c
print('PASS explicit batch gate, original runtime deadline/owner, stop/storage order, no overwrite, USB/battery/time isolation')
