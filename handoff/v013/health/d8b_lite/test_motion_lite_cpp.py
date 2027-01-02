"""C++ compact Q11 storage vs unquantized Python student on fixed synthetic splits."""
import os,sys,tempfile,subprocess,time
from pathlib import Path
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')
from test_motion_lite import cases,estimate,extract,summary
from motion_lite import correct_lite,raw_window
import numpy as np
here=Path(__file__).resolve().parent

def run(exe,x,a):
    x=x.astype(np.float32);a=a.astype(np.float32)
    inp='\n'.join([f'{len(x)} 50 2']+[' '.join(f'{v:.9g}' for v in row) for row in np.c_[x,a]])+'\n'
    t=time.perf_counter();r=subprocess.run([str(exe)],input=inp,text=True,capture_output=True,check=True).stdout.splitlines()
    sec=time.perf_counter()-t;model,rg,ig,mem=r[0].split()
    assert model in ('0','2')
    return ('none' if model=='0' else 'quad10'),np.array([float(rg),float(ig)]),np.array([list(map(float,z.split())) for z in r[1:]]),int(mem),sec
def main():
    with tempfile.TemporaryDirectory() as td:
        exe=Path(td)/'replay'
        subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror',str(here/'replay_motion_lite.cpp'),'-o',str(exe)],check=True)
        n=0;worst=0;maxgain=0;agree=0;different=[];t=[];mem=0
        for seed,count,nt in [(873012,2,2),(501962,3,3),(103132,2,2)]:
            for kind,i,(o,a,fs,truth) in cases(seed,count,nt):
                f=raw_window(o,a,fs)
                if f is None:continue
                x,a=f;x=x.astype(np.float32);a=a.astype(np.float32)
                py,p,model,g=correct_lite(x,a,fs,'quad10')
                m,gg,cpp,mem,seconds=run(exe,x,a);t.append(seconds)
                err=float(np.max(abs(py-cpp)));gd=float(np.max(abs(g-gg)))
                worst=max(worst,err);maxgain=max(maxgain,gd);n+=1
                xp=estimate(py,a.astype(float),fs).get('candidate_bpm')
                xc=estimate(cpp,a.astype(float),fs).get('candidate_bpm')
                if xp==xc and m==model:agree+=1
                else:different.append((seed,kind,i,m,model,xp,xc))
        print(f'cases={n} model+emitted={agree}/{n} max_wave_error={worst} max_gain_error={maxgain} workspace={mem} host_max_io_included_s={max(t)}')
        print('different',different)
        # No claim of perfect parity, record any boundary differences explicitly.
        assert worst<.001 and maxgain<.003 and agree>=.95*n
if __name__=='__main__':main()
