#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
build=$(mktemp -d); trap 'rm -rf "$build"' EXIT
for f in test_motion_spectrum test_motion_align replay_motion; do
 g++ -std=c++11 -O2 -Wall -Wextra -Werror "$f.cpp" -o "$build/$f"
done
"$build/test_motion_spectrum"
"$build/test_motion_align"
# Exercise the same replay CLI that private recorded datasets will use later.
python3 - "$build/replay_motion" <<'PY'
import math,subprocess,json,sys,tempfile
from pathlib import Path
p=sys.argv[1]
rows=['WMS1 500 252 1 1 1 1 1']
for i in range(500):
 t=i/50; pulse=45*math.sin(2*math.pi*1.2*t);art=100*math.sin(2*math.pi*1.85*t)
 rows.append(f'{100+20*i} {85000+round(.75*pulse+.8*art)} {120000+round(pulse+art)}')
for i in range(252):
 tm=80+40*i;t=(tm-100)/1000
 rows.append(f'{tm} {round(35*math.sin(2*math.pi*1.85*t))} {round(17.5*math.cos(2*math.pi*1.85*t))} 1000')
def call(data):return json.loads(subprocess.check_output([p],input='\n'.join(data)+'\n',text=True))
r=call(rows);assert r['reason']==0 and r['bpm'] in (70,75) and abs(r['raw_peak_hz']-1.85)<.11,r
with tempfile.TemporaryDirectory() as d:
 folder=Path(d);(folder/'synthetic.wms').write_text('\n'.join(rows)+'\n');(folder/'input.json').write_text(json.dumps([{'window':'synthetic.wms','old_bpm':0,'site':'wrist','reference_bpm':72}]))
 subprocess.run([sys.executable,'compare_local.py','--manifest',str(folder/'input.json'),'--replay',p,'--output',str(folder/'results.json')],check=True)
 summary=json.loads((folder/'results.json').read_text())['summary'];assert summary['old_valid']==0 and summary['new_valid']==1 and summary['new_reference_pairs']==1 and summary['new_reference_mae_bpm']<=5
rows[0]='WMS1 500 252 1 1 1 1 0';r=call(rows);assert r['bpm']==0 and r['reason']!=0
print('PASS actual offline replay CLI and unverified shutdown reject')
PY
