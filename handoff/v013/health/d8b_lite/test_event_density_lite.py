"""Synthetic parity of event-stage float32 memory compression only."""
from pathlib import Path
import subprocess
import sys
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'motion_spectrum'))
from wrist_integrated_d5 import prepare
from test_integrated_d5 import make,POS,NEG
rng=np.random.default_rng(33991)
cases=[]
for k in POS+NEG:
 for _ in range(2):
  o,a,fs,_=make(k,rng);f=prepare(o,a,fs)
  if not f.get('data_valid'):continue
  x=np.column_stack([f['y'],f['mo'],f['morph']]);s=np.column_stack([f['spec'],f['ac']])
  cases += [str(len(x))+'\n'+'\n'.join(' '.join(f'{v:.9g}' for v in row) for row in x)+'\n'+'\n'.join(' '.join(f'{v:.9g}' for v in row) for row in s)]
p=subprocess.run([str(Path(sys.argv[1]).resolve())],input='\n'.join(cases)+'\n',text=True,capture_output=True,check=True)
t=np.array([[float(v) for v in line.split()] for line in p.stdout.splitlines()])
assert len(t)==len(cases)
assert np.all(t[:,0]==t[:,1]),t
assert np.all(t[:,2]==t[:,3]),t
assert np.max(abs(t[:,4]-t[:,5]))<.001
assert np.max(abs(t[:,6]-t[:,7]))<.02
print('event windows',len(cases),'decisions/BPM/events parity',len(cases),'max quality error',np.max(abs(t[:,4]-t[:,5])),'max statistical BPM error',np.max(abs(t[:,6]-t[:,7])),'workspace bytes',int(t[0,8]))
