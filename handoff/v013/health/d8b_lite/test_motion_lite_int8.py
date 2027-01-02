"""Optional Q5/Q6 int8 motion workspace ablation. Default remains Q11/int16."""
import os,sys,tempfile,subprocess
from pathlib import Path
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')
from test_motion_lite_cpp import run,here
from test_motion_lite import cases,estimate,extract,summary
from motion_lite import correct_lite,raw_window
import numpy as np
def main():
    with tempfile.TemporaryDirectory() as td:
        variants={'q11':None,'q5':'WATCHY_LITE_MOTION_Q5_TEST','q6':'WATCHY_LITE_MOTION_Q6_TEST'}
        exe={}
        for k,macro in variants.items():
            exe[k]=Path(td)/k
            cmd=['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror']
            if macro:cmd+=['-D'+macro]
            subprocess.run(cmd+[str(here/'replay_motion_lite.cpp'),'-o',str(exe[k])],check=True)
        stat={k:dict(n=0,agree=0,wave=0.,gain=0.,mem=0,seconds=0.,differences=[]) for k in ('q5','q6')}
        output=[]
        for seed,count,nt in [(873012,2,2),(501962,3,3),(103132,2,2)]:
            for kind,i,(o,a,fs,truth) in cases(seed,count,nt):
                f=raw_window(o,a,fs)
                if f is None:
                    vals={k:dict(candidate_bpm=None,support='none') for k in variants}
                else:
                    x,a=f;x=x.astype(np.float32);a=a.astype(np.float32)
                    m,g,y,mem,sec=run(exe['q11'],x,a)
                    ref=extract(estimate(y,a.astype(float),fs));vals={'q11':ref}
                    for k in ('q5','q6'):
                        mm,gg,cpp,memory,seconds=run(exe[k],x,a)
                        v=extract(estimate(cpp,a.astype(float),fs));vals[k]=v
                        s=stat[k];s['n']+=1;s['mem']=memory;s['wave']=max(s['wave'],float(np.max(abs(y-cpp))));s['gain']=max(s['gain'],float(np.max(abs(g-gg))));s['seconds']=max(s['seconds'],seconds)
                        if mm==m and v['candidate_bpm']==ref['candidate_bpm']:s['agree']+=1
                        else:s['differences'].append((seed,kind,i,m,mm,ref['candidate_bpm'],v['candidate_bpm']))
                output.append(dict(kind=kind,i=i,truth=truth,values=vals))
        # Compare algorithm and quality outcomes against default Q11.
        for r in output:r['values']['teacher']=r['values']['q11']
        print('PARITY',stat)
        print('METRICS',{k:summary(output,k) for k in variants})
if __name__=='__main__':main()
