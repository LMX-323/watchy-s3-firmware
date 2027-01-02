"""Envelope-modulated nuisance correction. Offline only."""
import numpy as np
from scipy import ndimage
from wrist_peak_correction import _band
from wrist_peak_correction_d2 import _crossfit
from wrist_integrated_d5 import prepare,prepare_waveform
from wrist_integrated_d5b import LOCKED_D5,LOCKED_D5B
from wrist_local_consensus_d7 import baseline,run_stage

def modulated_design(a,fs):
    ix=np.arange(len(a));t=ix/fs
    base=_band(np.c_[a,np.linalg.norm(a,axis=1)],fs)
    v=a-np.median(a,axis=0)
    energy=np.sqrt(ndimage.uniform_filter1d(np.sum(v*v,axis=1),max(5,round(1.5*fs)),mode='nearest'))
    energy=(energy-np.median(energy))/max(10,np.std(energy))
    # Small and fixed model bank; never tune modulation frequency using PPG.
    phase=2*np.pi*.20*t
    slow=np.c_[(t-t.mean())/max(1,np.ptp(t)),np.sin(phase),np.cos(phase),np.clip(energy,-3,3)]
    D=np.concatenate([base,base*slow[:,0,None],base*slow[:,1,None],base*slow[:,2,None],base*slow[:,3,None]],axis=1)
    D-=D.mean(axis=0);D/=np.maximum(D.std(axis=0),3.)
    return D

def alternative(f,a):
    if not f.get('data_valid'):return f
    off=f['segment_offset'];fs=f['fs'];a=np.asarray(a,float)[off:off+f['n']]
    if np.linalg.norm(np.std(_band(a,fs),axis=0))<4:return f
    x=f['x'];old=f['pred'];d=modulated_design(a,fs)
    cand=[old,_crossfit(x,d,fs,False,.06),_crossfit(x,d,fs,True,.06)]
    e=np.maximum(np.sum(x*x,axis=0),1e-12)
    gain=np.array([1.-np.sum((x-p)**2,axis=0)/e for p in cand])
    j=int(np.argmax(gain.mean(axis=1)-np.array([0,.04,.04])))
    # Require both channels to benefit; do not alter one arbitrary channel.
    if j==0 or min(gain[j]-gain[0])<.025 or gain[j].mean()-gain[0].mean()<.065:return f
    p=cand[j];g=prepare_waveform(f['d3'],x,x-p,p,a,fs,off)
    g['correction_model']='modulated_local' if j==2 else 'modulated_global'
    return g

def analyze(o,a,fs=50.,combine=False):
    f=prepare(o,a,fs);g=alternative(f,a)
    r=run_stage(g,shape=True,local=True) if combine else baseline(g)
    r['correction_model']=g.get('correction_model','original')
    return r
