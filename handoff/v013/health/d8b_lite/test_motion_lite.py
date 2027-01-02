"""Separate locked dev/held-out synthetic comparison against exact frozen D8B."""
from pathlib import Path
import os,sys
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'motion_spectrum'))
from wrist_peak_correction import _spectrum
from wrist_peak_correction_d2 import correct
from wrist_integrated_d5 import reliability
from wrist_event_density_d8b import event_features,evaluate_events
from wrist_statistical_d8_frozen import B
from test_local_consensus_d7 import data
from test_statistical_count_d8 import additional,met
from motion_lite import correct_lite,raw_window,DESIGNS
import json,time

def prepared(y,a,fs=50.):
    mo,morph=reliability(y,a,fs)
    freq=np.arange(.60,3.01,.025);sp,amp=_spectrum(y,fs,freq)
    phase=np.real(sp[:,0]*np.conj(sp[:,1]))/np.maximum(abs(sp[:,0]*sp[:,1]),1e-12)
    power=amp**2/(2*np.maximum(np.mean(y*y,axis=0),1e-12))
    joint=np.sqrt(power[:,0]*power[:,1])*np.maximum(phase,0)
    bpms=np.arange(36.,181.);spec=[];ac=[]
    for T in 60/bpms:
        near=abs(freq-1/T)<=max(.075,fs/len(y));spec.append(float(np.max(joint[near],initial=0)))
        lag=max(1,round(T*fs));u=y[:-lag]-y[:-lag].mean(axis=0);v=y[lag:]-y[lag:].mean(axis=0)
        ac.append(float(np.min(np.sum(u*v,axis=0)/np.maximum(np.sqrt(np.sum(u*u,axis=0)*np.sum(v*v,axis=0)),1e-12))))
    return dict(data_valid=True,y=y,fs=fs,n=len(y),mo=mo,morph=morph,bpms=bpms,spec=np.array(spec),ac=np.array(ac))
def estimate(y,a,fs):return evaluate_events(event_features(prepared(y,a,fs),True),**B)
def cases(seed,n,nt):
    yield from data(seed,n,nt)
    r=np.random.default_rng(seed+327)
    for kind in ('weak_spike','regular_spike','noisy_spike'):
        for i in range(nt):yield kind,i,additional(kind,r)
def extract(v):return dict(candidate_bpm=v.get('candidate_bpm'),support=v.get('support','none'),quality=v.get('quality',0.),reason=v.get('reason'))
def evaluate(seed,n,nt,designs):
    rows=[]
    for k,i,(o,a,fs,t) in cases(seed,n,nt):
        old=o.tobytes();f=raw_window(o,a,fs)
        if f is None:
            output={x:dict(candidate_bpm=None,support='none',reason='contact') for x in ('teacher',)+tuple(designs)}
        else:
            x,a=f;yt,p,m,g=correct(x,a,fs)
            output={'teacher':extract(estimate(yt,a,fs))}
            for design in designs:
                y,p,m,g=correct_lite(x,a,fs,design)
                output[design]=extract(estimate(y,a,fs))
        assert old==o.tobytes()
        rows.append(dict(kind=k,i=i,truth=t,values=output))
    return rows
def summary(rows,key):
    m=met([(r['kind'],r['i'],r['truth'],r['values'][key]) for r in rows])
    values=[(r['values']['teacher']['candidate_bpm'],r['values'][key]['candidate_bpm']) for r in rows]
    m.update(accept_agreement=sum((a is None)==(b is None) for a,b in values),teacher_only=sum(a is not None and b is None for a,b in values),student_only=sum(a is None and b is not None for a,b in values),
        paired=sum(a is not None and b is not None for a,b in values),paired_within5=sum(a is not None and b is not None and abs(a-b)<=5 for a,b in values))
    return m
def main():
    dev=evaluate(873012,2,2,DESIGNS)
    sd={k:summary(dev,k) for k in ('teacher',)+DESIGNS}
    print('DEV',json.dumps(sd,default=lambda x:x.item()),flush=True)
    # Priority: unsupported false/wrong over fidelity; pressure controls are ambiguous but discourage additional outputs.
    def objective(k):
        m=sd[k];return (-m['false'],-m['wrong'],-max(0,m['pressure_candidates']-sd['teacher']['pressure_candidates']),m['good'],m['accept_agreement'],m['paired_within5'],k!='pair')
    chosen=max(DESIGNS,key=objective)
    print('LOCKED',chosen,flush=True)
    hold=evaluate(501962,3,3,(chosen,))
    sh={k:summary(hold,k) for k in ('teacher',chosen)}
    print('HOLDOUT',json.dumps(sh,default=lambda x:x.item()),flush=True)
    print(json.dumps(dict(dev=sd,chosen=chosen,holdout=sh),indent=2,default=lambda x:x.item()))
if __name__=='__main__':main()
