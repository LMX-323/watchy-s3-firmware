"""D2 experimental motion correction, optical-only coarse peak recognition.

Raw red/IR counts go unchanged to the original R/SpO2 pipeline; only a separate
HR analysis copy is corrected. This is an offline research estimator.
"""
import numpy as np
from scipy import signal, ndimage
from wrist_peak_correction import _band, _mad, _normalize, _spectrum

def _design(acc,fs,expanded):
    n=len(acc);i=np.arange(n)
    a=acc-np.median(acc,axis=0)
    base=_band(np.c_[acc,np.linalg.norm(acc,axis=1)],fs)
    quad=np.c_[a[:,0]**2,a[:,1]**2,a[:,2]**2,a[:,0]*a[:,1],a[:,0]*a[:,2],a[:,1]*a[:,2]]/100.
    features=np.c_[base,_band(quad,fs)]
    delays=[-.08,0,.08]
    if expanded:
        # Add jerk and magnitude changes, plus longer lag for mechanical coupling.
        jerk=np.gradient(base,axis=0)*fs/10
        absacc=_band(np.abs(a),fs)
        features=np.c_[features,jerk,absacc]
        delays=[-.12,-.04,.04,.12]
    D=np.concatenate([features[np.clip(i+round(s*fs),0,n-1)] for s in delays],axis=1)
    D-=np.mean(D,axis=0)
    D/=np.maximum(np.std(D,axis=0),3.)
    return D

def _crossfit(x,D,fs,local=False,ridge=.07):
    # Overlapping, held-out two-second blocks blended with tapered weights.
    # No coefficient uses the optical samples to which it is applied.
    n=len(x);idx=np.arange(n);width=max(60,round(2*fs));step=width//2;gap=round(.15*fs)
    pred=np.zeros_like(x);weights=np.zeros(n)
    for start in range(-step,n,step):
        end=min(n,start+width);lo=max(0,start)
        block=idx[lo:end]
        if len(block)<5:continue
        keep=(idx<lo-gap)|(idx>=end+gap)
        A=D[keep];Y=x[keep]
        if len(A)<max(100,2*D.shape[1]):continue
        base=np.ones(len(A))
        if local:base=.25+.75*np.exp(-.5*((idx[keep]-block.mean())/(3*fs))**2)
        w=base.copy()
        penalty=np.eye(A.shape[1])*len(A)*ridge
        for _ in range(3):
            coef=np.linalg.solve(A.T@(w[:,None]*A)+penalty,A.T@(w[:,None]*Y))
            r=Y-A@coef;e=np.sqrt(np.mean((r/np.maximum(_mad(r),.001))**2,axis=1))
            w=base*np.minimum(1,2.5/np.maximum(e,1e-12))
        blend=np.maximum(.03,np.hanning(width)[block-start])
        pred[block]+=blend[:,None]*(D[block]@coef);weights[block]+=blend
    pred/=np.maximum(weights[:,None],1e-12)
    clip=6*np.maximum(_mad(x),.003)
    return np.clip(pred,-clip,clip)

def correct(x,acc,fs):
    n=len(x);base_energy=np.maximum(np.sum(x*x,axis=0),1e-12)
    # Candidate models are selected on held-out waveform loss, never a target HR.
    names=['none'];predictions=[np.zeros_like(x)]
    if np.linalg.norm(np.std(_band(acc,fs),axis=0))>=4:
        for expanded in (False,True):
            D=_design(acc,fs,expanded)
            for local in (False,True):
                for ridge in (.008,.075):
                    names.append(('expanded' if expanded else 'quadratic')+('_local' if local else '_global')+f'_{ridge:g}')
                    predictions.append(_crossfit(x,D,fs,local,ridge))
    gain=[1-np.sum((x-q)**2,axis=0)/base_energy for q in predictions]
    # One model for both optical channels; no HR-based selection. Revert each
    # channel with no demonstrable held-out improvement.
    k=int(np.argmax([np.mean(np.maximum(g,0))-.02*(j!=0) for j,g in enumerate(gain)]))
    pred=predictions[k].copy();pred[:,gain[k]<.035]=0
    residual=x-pred
    return residual,pred,names[k],1-np.sum(residual**2,axis=0)/base_energy

def optical_peaks(y,fs):
    """Only optical samples enter this stage. No acceleration or motion gate."""
    n=len(y);r=dict(valid=False,bpm=None,reason='few_peaks',pairs=0,intervals=0,peaks=[])
    z=_normalize(y,fs);r['normalized']=z
    floors=np.maximum(.0020,.24*_mad(y))
    if np.min(_mad(y))<.0015:r['reason']='weak';return r
    peaksets=[]
    for ch in (0,1):
        peaks,pr=signal.find_peaks(z[:,ch],distance=max(1,round(.26*fs)),prominence=.35,height=.10)
        pp=[]
        for k,p in zip(peaks,pr['prominences']):
            if k<round(.24*fs) or k>=n-round(.24*fs):continue
            h=round(.23*fs)
            amplitude=y[k,ch]-max(y[max(0,k-h):k+1,ch].min(),y[k:min(n,k+h+1),ch].min())
            if amplitude>=floors[ch]:pp.append((int(k),float(p)))
        peaksets.append(pp)
    pairs=[];used=set();tol=round(.11*fs)
    for i,pr in peaksets[0]:
        cand=[(j,pj) for j,pj in peaksets[1] if abs(j-i)<=tol and j not in used]
        if not cand:continue
        j,pj=min(cand,key=lambda q:(abs(q[0]-i),-q[1]))
        center=round((i+j)/2)
        if pairs and center-pairs[-1][0]<round(.25*fs):continue
        l=max(0,center-round(.19*fs));u=min(n,center+round(.19*fs)+1)
        c=np.corrcoef(y[l:u].T)[0,1]
        if not np.isfinite(c) or c<.15:continue
        used.add(j);pairs.append((center,min(pr,pj)*max(c,0)))
    ticks=np.array([v[0] for v in pairs]);r['pairs']=len(ticks);r['paired_peaks']=ticks.tolist()
    if len(ticks)<5:return r
    # Full optical spectrum only; no checks against motion frequencies.
    f=np.arange(.60,3.01,.025);sp,am=_spectrum(y,fs,f)
    phase=np.real(sp[:,0]*np.conj(sp[:,1]))/np.maximum(abs(sp[:,0]*sp[:,1]),1e-12)
    power=am**2/(2*np.maximum(np.mean(y*y,axis=0),1e-12))
    joint=np.sqrt(power[:,0]*power[:,1])*np.maximum(phase,0)
    periods=sorted(set(round((b-a)/fs,2) for a in ticks for b in ticks if fs/3<=b-a<=fs/.6))
    paths=set()
    for p in periods:
        at={}
        for j,k in enumerate(ticks):
            best=[j]
            for i in range(j):
                if abs((k-ticks[i])/fs-p)>max(.085,.23*p):continue
                q=at[i]+[j]
                if len(q)>len(best) or (len(q)==len(best) and sum(pairs[a][1] for a in q)>sum(pairs[a][1] for a in best)):best=q
            at[j]=best
            if len(best)>=5:paths.add(tuple(best))
    if not paths:r['reason']='irregular';return r
    supported=[]
    for q in paths:
        ts=ticks[list(q)];ibi=np.diff(ts)/fs;per=np.median(ibi);rate=1/per
        if _mad(ibi)/per>.20 or np.max(abs(ibi-per))>max(.11,.26*per):continue
        if (ts[-1]-ts[0])/(n-1)<.40:continue
        # Check consistency with one independent optical spectrum, not motion.
        near=np.flatnonzero(abs(f-rate)<=max(.10,1.1*fs/n))
        if not len(near):continue
        k=int(near[np.argmax(joint[near])])
        if k==0 or k==len(f)-1 or phase[k]<.35 or min(am[k])<.0015:continue
        if joint[k]<.035:continue
        # Repeated observed shape: no invented beats, no forced heart rate.
        cycles=np.array([np.array([np.interp(np.linspace(a,b,24),np.arange(n),y[:,ch]) for ch in (0,1)]) for a,b in zip(ts[:-1],ts[1:])])
        cycles-=cycles.mean(axis=2,keepdims=True)
        cycles/=np.maximum(np.linalg.norm(cycles,axis=2,keepdims=True),1e-9)
        template=np.median(cycles,axis=0);template/=np.maximum(np.linalg.norm(template,axis=1,keepdims=True),1e-9)
        shape=float(np.median(np.min(np.sum(cycles*template[None,:,:],axis=2),axis=1)))
        if shape<.55:continue
        # Compact optical periodicity score; one repeatability check, no
        # half-window or independent motion rejection.
        l=int(round(per*fs));jitter=float(_mad(ibi)/per)
        aa=y[:-l]-np.mean(y[:-l],axis=0);bb=y[l:]-np.mean(y[l:],axis=0)
        ac=float(np.min(np.sum(aa*bb,axis=0)/np.maximum(np.sqrt(np.sum(aa*aa,axis=0)*np.sum(bb*bb,axis=0)),1e-12)))
        # A normalized peak train alone must not turn noise into a measurement.
        # A strong repeatable waveform or an unusually strong coherent spectrum
        # can support a low-confidence estimate without redundant checks.
        quality=.55*max(ac,0)+.45*min(1,float(joint[k]))
        w=len(q)+.20*sum(pairs[i][1] for i in q)+2*quality
        supported.append((w,ts,per,k,shape,ac,quality,jitter))
    if not supported:r['reason']='unconfirmed';return r
    supported.sort(key=lambda v:v[0],reverse=True);w,ts,per,k,shape,ac,quality,jitter=supported[0]
    r.update(candidate_bpm=int(5*round(60/per/5)),peaks=ts.tolist(),intervals=len(ts)-1,spectral_bpm=float(f[k]*60),shape=shape,autocorrelation=ac,quality=quality,jitter=jitter,score=float(joint[k]))
    if any(abs(60/v[2]-60/per)>12 and v[0]>.93*w for v in supported[1:]):r['reason']='ambiguous';return r
    if quality<.15:r['reason']='optical_repeatability';return r
    r.update(valid=True,bpm=r['candidate_bpm'],reason='estimate',support='higher' if quality>=.42 else 'weak',research_only=True)
    return r

def analyze(opt,acc,fs=50.,return_trace=False):
    result=dict(valid=False,bpm=None,reason='window',pairs=0,intervals=0,peaks=[])
    if not(300<=len(opt)<=1024 and len(acc)==len(opt) and 47<=fs<=53):return result
    # Preserve caller data (shape, values and dtype) for the existing R pipeline.
    raw=np.asarray(opt);hr=raw.astype(float,copy=True);acc=np.asarray(acc,float)
    if hr.shape!=(len(raw),2) or acc.shape!=(len(raw),3) or not np.isfinite(hr).all() or not np.isfinite(acc).all():
        result['reason']='invalid';return result
    if np.any(hr<12000) or np.any(hr>240000) or np.any(abs(acc)>4000):
        result['reason']='contact';return result
    dc=np.median(hr,axis=0)
    blocks=np.array([np.median(a,axis=0) for a in np.array_split(hr,max(2,round(len(hr)/(fs*.5))))])
    if np.any(np.ptp(blocks,axis=0)/dc>.07) or np.any(abs(np.diff(blocks,axis=0))/dc>.015):
        result['reason']='contact_shift';return result
    x=_band((hr/dc-1)*100,fs);y,pred,model,gain=correct(x,acc,fs)
    result=optical_peaks(y,fs);z=result.pop('normalized');result.update(model=model,gain=gain.tolist(),raw_mad=_mad(x).tolist(),residual_mad=_mad(y).tolist())
    if return_trace:result['trace']=(x,y,z,pred)
    return result
