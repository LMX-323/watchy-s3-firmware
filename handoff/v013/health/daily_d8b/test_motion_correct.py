"""Frozen D2 numerical parity (synthetic regression only; real corpus replay separate)."""
import pathlib, os, subprocess, tempfile, time
os.environ.setdefault("OPENBLAS_NUM_THREADS","1")
import numpy as np
import sys
here=pathlib.Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'motion_spectrum'))
from wrist_peak_correction import _band
from wrist_peak_correction_d2 import correct
models=['none']+[(('expanded' if e else 'quadratic')+('_local' if l else '_global')+f'_{r:g}') for e in (False,True) for l in (False,True) for r in (.008,.075)]
def run(exe,x,a):
    x=np.asarray(x,np.float32).astype(float);a=np.asarray(a,np.float32).astype(float)
    t=time.perf_counter()
    inp='\n'.join([f'{len(x)} 50']+[' '.join(f'{v:.9g}' for v in row) for row in np.c_[x,a]])+'\n'
    ans=subprocess.run([str(exe)],input=inp,text=True,capture_output=True,check=True).stdout
    elapsed=time.perf_counter()-t
    rows=ans.splitlines();model,g0,g1,memory=rows[0].split();return models[int(model)],np.array([float(g0),float(g1)]),np.array([list(map(float,row.split())) for row in rows[1:]]),int(memory),elapsed
def case(seed,n,motion):
    rng=np.random.default_rng(seed);t=np.arange(n)/50
    heart=np.column_stack([(.02 if motion else .01)*np.sin(2*np.pi*1.23*t),.032*np.sin(2*np.pi*1.23*t+.07)])
    a=np.column_stack([np.ones(n)*30,np.ones(n)*-20,np.ones(n)*1000])+rng.normal(0,.3,(n,3))
    if motion:
        a[:,0]+=motion*np.sin(2*np.pi*1.9*t)+.25*motion*np.sin(2*np.pi*.72*t)
        a[:,1]+=motion*.5*np.sin(2*np.pi*1.4*t+.7)+motion*.17*rng.normal(size=n)
        a[:,2]+=motion*.4*np.cos(2*np.pi*2.9*t)
    x=heart+np.c_[a[:,0],a[:,1]]*.0004+np.c_[np.gradient(a[:,1]),np.gradient(a[:,0])]*.0004+rng.normal(0,.002,(n,2))
    return _band(x,50),a
def nonlinear(seed,n):
    rng=np.random.default_rng(seed);t=np.arange(n)/50
    a=np.c_[rng.normal(30,60,n),rng.normal(-20,40,n),rng.normal(1000,80,n)]
    for c in range(3):a[:,c]+=100*np.sin((1.0+c*.31)*2*np.pi*t)
    center=a-np.median(a,axis=0);mode=seed%4
    if mode==0:sig=np.c_[np.abs(center[:,0]),np.abs(center[:,1])]*.004
    elif mode==1:sig=np.c_[np.gradient(a[:,1]),np.gradient(a[:,0])]*.004
    elif mode==2:sig=np.c_[a[:,0],a[:,1]]*(.01*(t[:,None]>n/100)-.005)
    else:sig=np.c_[np.abs(center[:,0]),np.gradient(a[:,0])]*(.008*(t[:,None]>n/100)-.003)
    sig+=np.c_[np.sin(2*np.pi*1.2*t),np.sin(2*np.pi*1.2*t+.2)]*.02
    return _band(sig,50),a
if __name__=='__main__':
    with tempfile.TemporaryDirectory() as td:
        exe=pathlib.Path(td)/'test'
        subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror',str(here/'test_motion_correct.cpp'),'-o',str(exe)],check=True)
        for seed,n,m in [(1,300,0),(2,500,20),(3,600,100),(4,700,300),(5,501,40),(6,699,120),(1,400,-1),(2,400,-1),(3,400,-1),(4,400,-1),(4,700,-1)]:
            x,a=case(seed,n,m) if m>=0 else nonlinear(seed,n);x=x.astype(np.float32).astype(float);a=a.astype(np.float32).astype(float)
            py,pred,method,gain=correct(x,a,50)
            got,gg,cpp,memory,seconds=run(exe,x,a)
            err=np.max(abs(py-cpp))
            print(f'n={n} model={got} expected={method} max_diff={err:.4g} gain_diff={max(abs(gg-gain)):.3g} host_seconds={seconds:.3f} workspace={memory}',flush=True)
            assert got==method and err<5e-5 and max(abs(gg-gain))<2e-5,(got,method,err,gg,gain)
        print('PASS frozen D2 correction synthetic parity; no device timing or clinical accuracy implied')
