"""D7 alternate: explicit competition among frequency hypotheses."""
import numpy as np
from scipy import signal
from wrist_integrated_d5 import evaluate
from wrist_integrated_d5b import LOCKED_D5, LOCKED_D5B, refine
from wrist_local_consensus_d7 import lobe_prior, local_prior

def frequency_support(f):
    y=f['y'];p=f['pred'];x=f['x'];fs=f['fs'];n=len(y)
    bp=f['bpms'];t=np.arange(n)/fs
    # Align Fourier projections at exactly the same frequencies across
    # optical, predicted nuisance and optical residual copies.
    W=np.hanning(n);E=np.exp(-2j*np.pi*bp[:,None]*t[None,:]/60)*W[None,:]
    X=E@x;Y=E@y;P=E@p
    energy=np.sqrt(np.abs(Y[:,0]*Y[:,1]))
    phase=np.real(Y[:,0]*np.conj(Y[:,1]))/np.maximum(energy**2,1e-12)
    # Motion prediction can reduce confidence but never erase a frequency.
    pred=np.clip(np.sqrt(np.abs(P[:,0]*P[:,1]))/np.maximum(np.sqrt(np.abs(X[:,0]*X[:,1])),1e-12),0,1)
    optical=energy/ max(float(energy.max()),1e-12)*np.maximum(0,phase)
    local=np.clip((local_prior(f)-1)/.65,0,1)
    recurrence=np.maximum(f['ac'],0)
    full=optical*(.45+.3*recurrence+.25*local)*(1-.35*pred)
    return optical,full,recurrence,local,pred

def spectral_hypothesis(f,minimum=.20,accept=.29):
    if not f.get('data_valid'):
        return refine(f,evaluate(f,**LOCKED_D5),LOCKED_D5,LOCKED_D5B)
    cfg=dict(LOCKED_D5)
    r=evaluate(f,trace=True,**cfg)
    b=refine(f,r,cfg,LOCKED_D5B);b.pop('trace',None)
    if 'trace' not in r:return b
    q,g,_=r['trace'];opt,spec,ac,loc,pred=frequency_support(f);bp=f['bpms']
    if not np.any(g>0):return b
    # Frequency modes receive soft support from an actual peak-chain graph.
    lobe=np.clip((lobe_prior(f)-1)/.4,0,1)
    fused=g*(1+.8*spec+.35*lobe)
    k=int(np.argmax(fused))
    pri=1+.8*spec+.35*lobe
    cfg['threshold']=minimum
    trial=evaluate(f,period_prior=pri,**cfg)
    if trial.get('candidate_bpm') is None:return b
    c=trial['candidate_bpm'];i=int(np.argmin(abs(bp-c)))
    near=np.abs(bp-c)<=5
    j=int(np.argmax(np.where(near,fused,0)))
    # Alternative mode must have margin or remain merely experimental.
    alternatives=(abs(bp-bp[k])>=12)
    ratio=float(np.max(fused[alternatives],initial=0)/max(fused[k],1e-9))
    if b.get('support')=='higher':return b
    if b.get('candidate_bpm') is not None and abs(b['candidate_bpm']-c)<=5:return b
    # Rescue and replacement require dual optical periodicity, repeated
    # block recurrence, and nontrivial chain support. No motion magnitude veto.
    if (trial['paired']<4 or trial['direct_matches']<4 or trial['coverage']<.5 or
        trial['interval_eff_s']<3.5 or ac[j]<.14 or loc[j]<.15 or
        spec[j]<accept or ratio>.90):return b
    trial.update(reason='frequency_time_consensus',support='weak',research_only=True,
                 frequency_score=float(spec[j]),alternative_ratio=ratio,
                 motion_prediction_fraction=float(pred[j]))
    return trial
