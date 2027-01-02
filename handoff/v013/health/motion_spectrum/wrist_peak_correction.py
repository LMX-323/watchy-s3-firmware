"""Experimental wrist peak correction D; research estimates only, not SpO2.
Input: contiguous, time-valid contact red/IR pairs + aligned XYZ at ~50 Hz.
No interpolation or generation of optical samples. No dependency on prior HR.
"""
import numpy as np
from scipy import signal, ndimage

def _band(x, fs, low=.48, high=4.5):
    return signal.sosfiltfilt(signal.butter(2,[low,high],fs=fs,btype="bandpass",output="sos"),x,axis=0)

def _mad(x,axis=0):
    return 1.4826*np.median(np.abs(x-np.median(x,axis=axis,keepdims=True)),axis=axis)

def _artifact(x, acc, fs):
    # Three directional components + dynamic magnitude; include short +/- 80 ms lag.
    # Robust ridge prevents a few large movements dominating the fit.
    n=len(x); ac=_band(np.c_[acc,np.linalg.norm(acc,axis=1)],fs)
    # Smooth nonlinear optical coupling can yield harmonics of the motion frequency.
    a=acc-np.median(acc,axis=0)
    quad=np.c_[a[:,0]**2,a[:,1]**2,a[:,2]**2,a[:,0]*a[:,1],a[:,0]*a[:,2],a[:,1]*a[:,2]]
    nonlinear=_band(quad/100.,fs)
    refs=np.c_[ac,nonlinear]
    lag=max(1,round(.08*fs))
    idx=np.arange(n)
    raw=np.concatenate([refs[np.clip(idx+l,0,n-1)] for l in (-lag,0,lag)],axis=1)
    # Scale by actual motion: tiny accelerometer noise is not an explanatory regressor.
    scales=np.maximum(np.std(raw,axis=0),3.)
    D=raw/scales
    D-=D.mean(axis=0)
    if np.linalg.norm(np.std(ac[:,:3],axis=0))<4:
        return x.copy(),np.zeros_like(x),ac
    pred=np.zeros_like(x)
    # Out-of-fold, contiguous-block predictions; no exact pulse fitting.
    split=np.array_split(np.arange(n),5)
    for test in split:
        keep=np.ones(n,bool);keep[max(0,test[0]-lag):min(n,test[-1]+lag+1)]=False
        A=D[keep]; Y=x[keep]; w=np.ones(len(A))
        for _ in range(3):
            coef=np.linalg.solve(A.T@(w[:,None]*A)+np.eye(A.shape[1])*len(A)*.08,A.T@(w[:,None]*Y))
            r=Y-A@coef
            e=np.sqrt(np.mean((r/np.maximum(_mad(r),.001))**2,axis=1))
            w=np.minimum(1,2.5/np.maximum(e,1e-9))
        pred[test]=D[test]@coef
    # Bounded subtraction: prediction cannot create a strong oscillation absent in raw optical.
    peakscale=np.maximum(_mad(x),.003)
    pred=np.clip(pred,-6*peakscale,6*peakscale)
    # If held-out prediction does not reduce optical energy, do not subtract it.
    gains=1-np.sum((x-pred)**2,axis=0)/np.maximum(np.sum(x*x,axis=0),1e-12)
    pred[:,gains<.04]=0
    return x-pred,pred,ac

def _normalize(x,fs):
    # Local 2.2s robust scale. Floor prevents quiet noise being magnified.
    size=max(5,round(2.2*fs)|1)
    local=1.4826*ndimage.median_filter(abs(x-ndimage.median_filter(x,size=(size,1),mode='nearest')),size=(size,1),mode='nearest')
    scale=np.maximum(local,np.maximum(.4*_mad(x),.002))
    scale=ndimage.gaussian_filter1d(scale,.18*fs,axis=0,mode='nearest')
    return np.tanh(x/np.maximum(scale,.002))

def _spectrum(x,fs,freq):
    w=signal.windows.hann(len(x));t=np.arange(len(x))/fs
    sp=np.exp(-2j*np.pi*freq[:,None]*t)@(signal.detrend(x,axis=0)*w[:,None])*2/w.sum()
    amp=abs(sp)
    return sp,amp

def analyze(opt,acc,fs=50.,return_trace=False):
    result=dict(valid=False,bpm=None,reason="window",peaks=[],pairs=0,intervals=0)
    n=len(opt)
    def fail(why):
        result["reason"]=why
        return result
    if not (300<=n<=1024 and 47<=fs<=53 and len(acc)==n):return result
    opt=np.asarray(opt,dtype=float);acc=np.asarray(acc,dtype=float)
    if opt.shape!=(n,2) or acc.shape!=(n,3) or not np.isfinite(opt).all() or not np.isfinite(acc).all():return fail("invalid")
    if np.any(opt<12000) or np.any(opt>240000) or np.any(abs(acc)>4000):return fail("contact")
    # Preserve gross drift and contact-step rejection; normalization is never used to repair contact loss.
    dc=np.median(opt,axis=0)
    blocks=np.array([np.median(y,axis=0) for y in np.array_split(opt,max(2,round(n/(fs*.5))))])
    if np.any(np.ptp(blocks,axis=0)/dc>.07) or np.any(abs(np.diff(blocks,axis=0))/dc>.015):return fail("contact_shift")
    x=_band((opt/dc-1)*100,fs)
    y,pred,ac=_artifact(x,acc,fs)
    z=_normalize(y,fs)
    result.update(raw_mad=_mad(x).tolist(),residual_mad=_mad(y).tolist(),removed_rms=np.sqrt(np.mean(pred**2,axis=0)).tolist())
    if return_trace:result["trace"]=(x,y,z,pred,ac)
    if np.any(_mad(y)<.0015):return fail("weak_residual")
    # Candidate peaks must exist in both original residual channels, not just normalized noise.
    # Detect on normalized trace but require local prominence and raw amplitude.
    pks=[]
    for ch in range(2):
        peaks,prop=signal.find_peaks(z[:,ch],distance=max(1,round(.27*fs)),prominence=.40,height=.12)
        keep=[]
        for k,pr in zip(peaks,prop["prominences"]):
            if k<round(.30*fs) or k>=n-round(.30*fs):continue
            h=round(.23*fs)
            prominence=y[k,ch]-max(np.min(y[max(0,k-h):k+1,ch]),np.min(y[k:min(n,k+h+1),ch]))
            if prominence<max(.0025,.30*_mad(y)[ch]):continue
            keep.append((int(k),float(pr),float(prominence)))
        pks.append(keep)
    pairs=[];match=max(1,round(.10*fs))
    for i,pr,ar in pks[0]:
        candidates=[(j,pj,aj) for j,pj,aj in pks[1] if abs(i-j)<=match]
        if not candidates:continue
        j,pj,aj=min(candidates,key=lambda q:(abs(q[0]-i),-q[1]))
        center=round((i+j)/2)
        if pairs and (j==pairs[-1][3] or center-pairs[-1][0]<round(.27*fs)):continue
        # Shape agreement in local peak neighbourhood; not amplitude identity.
        half=round(.19*fs);lo=max(0,center-half);hi=min(n,center+half+1)
        u=y[lo:hi];c=np.corrcoef(u.T)[0,1]
        if not np.isfinite(c) or c<.25:continue
        pairs.append((center,min(pr,pj)*max(0,c),i,j))
    result["pairs"]=len(pairs);result["paired_peaks"]=[q[0] for q in pairs]
    if len(pairs)<5:return fail("few_dual_peaks")
    # Select the longest observed train with consistent intervals. Can skip a false peak,
    # but cannot insert a beat or bridge a missing sample/beat.
    ticks=np.array([q[0] for q in pairs])
    # Frequency support derived from corrected raw amplitudes (not clipped/normalized signal).
    freqs=np.arange(.60,3.01,.025)
    sp,amp=_spectrum(y,fs,freqs); _,motion_amp=_spectrum(ac[:,:3],fs,freqs)
    motion=np.linalg.norm(motion_amp,axis=1)
    phase=np.real(sp[:,0]*np.conj(sp[:,1]))/np.maximum(abs(sp[:,0]*sp[:,1]),1e-12)
    power=amp**2/(2*np.maximum(np.mean(y*y,axis=0),1e-12))
    joint=np.sqrt(power[:,0]*power[:,1])*np.maximum(phase,0)
    result["strongest_optical_bpm"]=float(freqs[np.argmax(joint)]*60)
    paths=[]
    # Each hypothesis based on an actual pair distance; never constrain around an expected HR.
    periods=sorted(set(round((b-a)/fs,2) for a in ticks for b in ticks if fs/3<=b-a<=fs/.6))
    for period in periods:
        paths_at={}
        for j,k in enumerate(ticks):
            best=[j]
            for i in range(j):
                dt=(k-ticks[i])/fs
                if abs(dt-period)>max(.075,.20*period):continue
                q=paths_at[i]+[j]
                if len(q)>len(best) or (len(q)==len(best) and sum(pairs[a][1] for a in q)>sum(pairs[a][1] for a in best)):best=q
            paths_at[j]=best
            if len(best)>=5:paths.append(best)
    if not paths:return fail("irregular")
    unique={tuple(q) for q in paths}
    supported=[];motion_reject=0
    for q in unique:
        ts=ticks[list(q)];ibi=np.diff(ts)/fs;period=np.median(ibi);f=1/period
        if np.max(abs(ibi-period))>max(.105,.23*period) or _mad(ibi)/period>.17:continue
        if (ts[-1]-ts[0])/(n-1)<.43:continue
        # Validate spectral peak close to beat spacing, with independent raw dual-channel evidence.
        radius=max(.09,1.1*fs/n)
        kset=np.flatnonzero(abs(freqs-f)<=radius)
        if not len(kset):continue
        k=int(kset[np.argmax(joint[kset])])
        if phase[k]<.50 or min(amp[k])<.0015 or joint[k]<.025:continue
        if k==0 or k==len(freqs)-1:continue
        # Check raw residual power versus competing separated peak.
        far=abs(freqs-freqs[k])>max(.30,2*fs/n)
        if joint[k]<.72*np.max(joint[far],initial=0):continue
        # If the apparent heart frequency is strongly represented in motion, the
        # regression cannot prove which source produced it; reject ambiguous overlap.
        mwin=abs(freqs-freqs[k])<=max(.10,fs/n)
        mo=float(motion[mwin].max())
        mrms=float(np.linalg.norm(np.std(ac[:,:3],axis=0)))
        if mo>max(22.,.28*mrms) or (mo>10 and mo>.55*max(motion.max(),1)):
            motion_reject+=1;continue
        weight=len(q)+.25*sum(pairs[i][1] for i in q)+2*joint[k]
        supported.append((weight,ts,period,k,mo,float(joint[k]),float(_mad(ibi)/period)))
    if not supported:return fail("motion_overlap" if motion_reject else "unconfirmed_train")
    supported.sort(key=lambda q:q[0],reverse=True)
    best=supported[0];_,ts,per,k,mo,score,jitter=best
    # Competing distinct pulse trains of almost equal support are ambiguous.
    if any(abs(60/q[2]-60/per)>12 and q[0]>.92*best[0] for q in supported[1:]):return fail("ambiguous")
    # A candidate train is useful for visualization, not necessarily an output.
    result.update(candidate_bpm=int(5*round(60/per/5)),peaks=ts.tolist(),intervals=len(ts)-1,period=float(per),jitter=jitter,spectral_bpm=float(freqs[k]*60),motion_at_peak=mo,score=score)
    # Validate repeated morphology on observed cycles, independently of peak height.
    cycles=np.array([np.array([np.interp(np.linspace(a,b,32),np.arange(n),y[:,ch]) for ch in (0,1)]) for a,b in zip(ts[:-1],ts[1:])])
    cycles-=cycles.mean(axis=2,keepdims=True)
    cycles/=np.maximum(np.linalg.norm(cycles,axis=2,keepdims=True),1e-9)
    template=np.median(cycles,axis=0);template/=np.maximum(np.linalg.norm(template,axis=1,keepdims=True),1e-9)
    corr=np.sum(cycles*template[None,:,:],axis=2)
    if np.median(np.min(corr,axis=1))<.65 or np.min(np.median(corr,axis=0))<.68:return fail("inconsistent_shape")
    # Global spectral support must survive in two independent time halves.
    for q in np.array_split(y,2):
        zsp,za=_spectrum(q,fs,freqs)
        zp=za**2/(2*np.maximum(np.mean(q*q,axis=0),1e-12))
        zphase=np.real(zsp[:,0]*np.conj(zsp[:,1]))/np.maximum(abs(zsp[:,0]*zsp[:,1]),1e-12)
        zj=np.sqrt(zp[:,0]*zp[:,1])*np.maximum(zphase,0)
        near=abs(freqs-freqs[k])<=max(.14,1.1*fs/n)
        if zj[near].max()<max(.10,.65*zj.max()):return fail("half_spectrum")
    if score<.13:return fail("weak_period")
    # Regular intervals in one chance noise burst are insufficient. Test the
    # full corrected waveform at the train's measured period.
    lag=int(round(per*fs)); lags=range(max(1,lag-round(.08*lag)),lag+round(.08*lag)+1)
    acf=[]
    for l in lags:
        aa=y[:-l]-y[:-l].mean(axis=0);bb=y[l:]-y[l:].mean(axis=0)
        acf.append(np.sum(aa*bb,axis=0)/np.maximum(np.sqrt(np.sum(aa*aa,axis=0)*np.sum(bb*bb,axis=0)),1e-12))
    result["period_autocorrelation"]=float(np.max(np.min(acf,axis=1)))
    if result["period_autocorrelation"]<.42:return fail("weak_autocorrelation")
    # Motion at subharmonics may create a false pulse even if direct overlap is small.
    mf=np.arange(.3,3.01,.025);_,ma=_spectrum(ac[:,:3],fs,mf);ma=np.linalg.norm(ma,axis=1)
    half=abs(mf-freqs[k]/2)<=max(.06,.65*fs/n)
    if np.any(half) and ma[half].max()>max(25.,.65*ma.max()):return fail("motion_harmonic")
    result.update(valid=True,bpm=result["candidate_bpm"],reason="estimate")
    return result
