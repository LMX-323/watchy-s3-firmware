"""Research-only lower-cost held-out motion correction; NOT frozen D2/D8B.

Each candidate design is limited to 4–12 regressors, six or seven overlapping
held-out blocks, two IRLS fits, float32 feature and matrix arithmetic. Candidate
selection is independent of HR: held-out optical energy gain only, then remove
a channel only if its own gain meets the original >=3.5% criterion.
"""
import numpy as np
from wrist_peak_correction import _band, _mad

# Named development candidates. Select a design on DEVELOPMENT data only.
DESIGNS=('base4','quad10','mix10','lag12','abs10','pair')
def _design(acc,fs,design):
    n=len(acc);a=acc-np.median(acc,axis=0)
    base=_band(np.c_[acc,np.linalg.norm(acc,axis=1)],fs)
    if design=='base4':raw=base
    elif design=='quad10':
        raw=np.c_[base,_band(np.c_[a[:,0]**2,a[:,1]**2,a[:,2]**2,a[:,0]*a[:,1],a[:,0]*a[:,2],a[:,1]*a[:,2]]/100.,fs)]
    elif design=='mix10':
        raw=np.c_[base,_band(a*a/100.,fs),np.gradient(base[:,:3],axis=0)*fs/10.]
    elif design=='abs10':
        raw=np.c_[base,_band(np.abs(a),fs),np.gradient(base[:,:3],axis=0)*fs/10.]
    elif design=='lag12':
        i=np.arange(n);lag=round(.08*fs)
        raw=np.c_[base[np.clip(i-lag,0,n-1)],base,base[np.clip(i+lag,0,n-1)]]
    else: raise ValueError('unknown design')
    D=raw.astype(np.float32); D-=D.mean(axis=0)
    D/=np.maximum(D.std(axis=0),3.)
    return D
def _crossfit(x,D,fs):
    n=len(x);idx=np.arange(n)
    # 1/5-window stride, 2/5-window holdout with taper. Gap and local kernel
    # retain actual D2 units (0.15 s, 3 s), no optical sample leakage.
    step=max(60,int(np.ceil(n/5)));width=2*step;gap=round(.15*fs)
    pred=np.zeros_like(x);blend=np.zeros(n,np.float32)
    hann=np.hanning(width).astype(np.float32)
    for start in range(-step,n,step):
        lo=max(0,start);end=min(n,start+width);block=idx[lo:end]
        if len(block)<5:continue
        keep=(idx<lo-gap)|(idx>=end+gap);A=D[keep];Y=x[keep]
        if len(A)<max(100,2*D.shape[1]):continue
        base=(.25+.75*np.exp(-.5*((idx[keep]-block.mean())/(3*fs))**2)).astype(np.float32)
        w=base.copy();penalty=np.eye(A.shape[1],dtype=np.float32)*np.float32(len(A)*.075)
        for it in range(2):
            coef=np.linalg.solve(A.T@(w[:,None]*A)+penalty,A.T@(w[:,None]*Y))
            if it==0:
                res=Y-A@coef
                scale=np.maximum(_mad(res),.001)
                e=np.sqrt(np.mean((res/scale)**2,axis=1))
                w=base*np.minimum(1,2.5/np.maximum(e,1e-12))
        taper=np.maximum(.03,hann[block-start])
        pred[block]+=taper[:,None]*(D[block]@coef);blend[block]+=taper
    pred/=np.maximum(blend[:,None],1e-12)
    clip=6*np.maximum(_mad(x),.003)
    return np.clip(pred,-clip,clip)
def correct_lite(x,acc,fs=50.,design='quad10'):
    """API matches D2 correct: (corrected, predicted, model_name, gains)."""
    if fs!=50 or not 300<=len(x)<=700 or np.shape(x)!=(len(x),2) or np.shape(acc)!=(len(x),3) or not np.isfinite(x).all() or not np.isfinite(acc).all() or np.any(abs(acc)>4000):
        raise ValueError('invalid data')
    x=np.asarray(x,np.float32);acc=np.asarray(acc,np.float64)
    if np.linalg.norm(np.std(_band(acc,fs),axis=0))<4:
        return x.copy(),np.zeros_like(x),'none',np.zeros(2)
    base_energy=np.maximum(np.sum(x*x,axis=0),1e-12)
    best=0.;model='none';prediction=np.zeros_like(x)
    # Pair pools only two alternatives. No model chooses on estimated HR.
    choices=('quad10','mix10') if design=='pair' else (design,)
    for kind in choices:
        p=_crossfit(x,_design(acc,fs,kind),fs)
        gain=1-np.sum((x-p)**2,axis=0)/base_energy
        score=float(np.mean(np.maximum(gain,0))-.02)
        if score>best:
            model=kind;best=score;prediction=p.copy();prediction[:,gain<.035]=0
    y=x-prediction
    return y,prediction,model,1-np.sum(y*y,axis=0)/base_energy

# Frozen contact/segment selection, unchanged from D3 wrapper; no rejected
# contact step/saturation repaired by motion compensation.
def raw_window(opt,acc,fs):
    hr=np.asarray(opt,float);acc=np.asarray(acc,float)
    if fs!=50 or not 300<=len(hr)<=700 or hr.shape!=(len(hr),2) or acc.shape!=(len(hr),3) or not np.isfinite(hr).all() or not np.isfinite(acc).all():return None
    if np.any(hr<12000) or np.any(hr>240000) or np.any(abs(acc)>4000):return None
    dc=np.median(hr,axis=0)
    parts=np.array_split(np.arange(len(hr)),max(2,round(len(hr)/(fs*.5))))
    blocks=np.array([np.median(hr[a],axis=0) for a in parts])
    if np.any(np.ptp(blocks,axis=0)/dc>.07):return None
    jumps=np.flatnonzero(np.any(abs(np.diff(blocks,axis=0))/dc>.015,axis=1))
    if len(jumps):
        bounds=[];lo=0
        for j in jumps:
            hi=int(parts[j][0])
            if hi>lo:bounds.append((lo,hi))
            lo=max(lo,int(parts[j+1][-1])+1)
        if len(hr)>lo:bounds.append((lo,len(hr)))
        if not bounds:return None
        lo,hi=max(bounds,key=lambda q:q[1]-q[0])
        if hi-lo<300:return None
        hr=hr[lo:hi];acc=acc[lo:hi];dc=np.median(hr,axis=0)
    return _band((hr/dc-1)*100,fs),acc
