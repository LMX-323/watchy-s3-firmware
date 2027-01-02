"""D3 experimental fuzzy interval fit, no clinical output.

Correct HR-only optical copy using D2, then estimate a dominant period from
observed peak spacing, morphology and optical periodicity. Missing beats are
never synthesized; no accelerometer motion veto after correction.
"""
import numpy as np
from scipy import signal
from wrist_peak_correction import _band,_mad,_normalize,_spectrum
from wrist_peak_correction_d2 import correct

def weighted_median(v,w):
    i=np.argsort(v);v=np.asarray(v)[i];w=np.asarray(w)[i]
    return float(v[np.searchsorted(np.cumsum(w),.5*np.sum(w))])

def observed(y,fs):
    n=len(y);z=_normalize(y,fs);pks=[]
    floor=np.maximum(.0018,.20*_mad(y));half=round(.18*fs)
    for ch in (0,1):
        pk,pr=signal.find_peaks(z[:,ch],distance=max(1,round(.25*fs)),prominence=.30,height=.06)
        pp=[]
        for k,p in zip(pk,pr['prominences']):
            if k<round(.22*fs) or k>=n-round(.22*fs):continue
            lo=max(0,k-half);hi=min(n,k+half+1)
            a=y[k,ch]-max(y[lo:k+1,ch].min(),y[k:hi,ch].min())
            if a>=floor[ch]:pp.append((int(k),float(p),float(a)))
        pks.append(pp)
    # Soft dual channel evidence: unmatched peaks can contribute, but carry
    # substantially smaller weight, and may never independently establish HR.
    peaks=[];used=set();tol=max(1,round(.12*fs))
    for i,p,a in pks[0]:
        cs=[(j,q,b) for j,q,b in pks[1] if abs(i-j)<=tol and j not in used]
        if cs:
            j,q,b=min(cs,key=lambda x:(abs(x[0]-i),-x[1]));used.add(j)
            k=round((i+j)/2);lo=max(0,k-half);hi=min(n,k+half+1)
            c=np.corrcoef(y[lo:hi].T)[0,1]
            if not np.isfinite(c):c=0.
            weight=min(1.0,.55+.25*max(0,c)+.12*min(p,q))
            peaks.append((k,weight,True))
        else:peaks.append((i,.27+min(.10,.05*p),False))
    for j,q,b in pks[1]:
        if j not in used:peaks.append((j,.27+min(.10,.05*q),False))
    peaks.sort()
    # Suppress duplicate shoulders within 0.22s; keep strongest observed peak.
    merged=[]
    for v in peaks:
        if merged and v[0]-merged[-1][0]<round(.22*fs):
            if v[1]>merged[-1][1]:merged[-1]=v
        else:merged.append(v)
    return merged,z

def fit_period(y,fs,return_trace=False):
    result=dict(candidate_bpm=None,reason='no_peaks',research_only=True,paired=0,peaks=[],direct_matches=0)
    if not(300<=len(y)<=1024 and 47<=fs<=53) or y.shape!=(len(y),2) or not np.isfinite(y).all():return result
    if np.all(_mad(y)<.0015):result['reason']='weak';return result
    pk,z=observed(y,fs);ticks=np.array([p[0] for p in pk],dtype=int);weights=np.array([p[1] for p in pk],dtype=float);paired=np.array([p[2] for p in pk],dtype=bool)
    result.update(peak_count=len(pk),paired=int(sum(paired)),detected_peaks=ticks.tolist(),paired_peaks=ticks[paired].tolist())
    if len(pk)<5 or sum(paired)<2:return result
    n=len(y);freqs=np.arange(.60,3.01,.025);sp,amp=_spectrum(y,fs,freqs)
    phase=np.real(sp[:,0]*np.conj(sp[:,1]))/np.maximum(abs(sp[:,0]*sp[:,1]),1e-12)
    power=amp**2/(2*np.maximum(np.mean(y*y,axis=0),1e-12))
    joint=np.sqrt(power[:,0]*power[:,1])*np.maximum(phase,0)
    # Candidate period curve determined without prior HR. Direct intervals
    # dominate; two/three-period gaps count only as weak evidence of spacing.
    bpms=np.arange(36.,181.,1.0);periods=60/bpms
    edges=[]
    for i,a in enumerate(ticks):
        for j in range(i+1,min(len(ticks),i+5)):
            dt=(ticks[j]-a)/fs
            if dt>3*1.667:break
            w=np.sqrt(weights[i]*weights[j])*(.75**(j-i-1))
            # Local peak shape correlation works as a soft weight, not a veto.
            half=round(.16*fs); u=y[max(0,a-half):a+half+1]; b=ticks[j];v=y[max(0,b-half):b+half+1]
            shape=0
            if len(u)==len(v):
                uu=u-u.mean(axis=0);vv=v-v.mean(axis=0)
                cc=np.sum(uu*vv,axis=0)/np.maximum(np.sqrt(np.sum(uu*uu,axis=0)*np.sum(vv*vv,axis=0)),1e-12)
                shape=float(max(0,np.mean(cc)))
            w*=.65+.35*shape
            edges.append((i,j,dt,w))
    def score(T):
        # Find best time-ordered chain of actual observations. Skip a spurious
        # peak or span a missing cycle, but never add an artificial peak.
        best=np.zeros(len(ticks));parent=np.full(len(ticks),-1);multip=np.zeros(len(ticks),int);matched=np.zeros(len(ticks))
        for i,j,dt,w in edges:
            m=int(round(dt/T))
            if m<1 or m>3:continue
            err=abs(dt/m-T)/T
            if err>.30:continue
            q=w*np.exp(-.5*(err/.15)**2)*[0,1,.42,.18][m]
            if q<.10:continue
            trial=best[i]+q
            if trial>best[j]:best[j]=trial;parent[j]=i;multip[j]=m;matched[j]=q
        k=int(np.argmax(best));chain=[k];ms=[];ws=[]
        while parent[k]>=0:
            ms.append(int(multip[k]));ws.append(float(matched[k]));k=int(parent[k]);chain.append(k)
        chain=chain[::-1];ms=ms[::-1];ws=ws[::-1]
        ts=ticks[chain];direct=ms.count(1)
        if len(ts)<2:return 0,chain,ms,ws,0,0,0,0
        cover=(ts[-1]-ts[0])/(n-1);expected=max(1,(ts[-1]-ts[0])/fs/T)
        interval=float(sum(ws)/max(1,expected))
        # Downweight chain that covers only a tiny fragment or has few direct intervals.
        interval*=np.sqrt(max(0,cover))*min(1,direct/4)*min(1,sum(paired[chain])/3)
        # Avoid favoring an artificially slow half-rate by discarding many
        # observed high-weight peers. Single-channel shoulders have lower weight.
        inside=(ticks>=ts[0])&(ticks<=ts[-1])
        retained=float(np.sum(weights[chain])/max(np.sum(weights[inside]),1e-9))
        interval*=.45+.55*retained
        fr=1/T;kset=np.flatnonzero(abs(freqs-fr)<=max(.075,fs/n))
        spectral=float(np.max(joint[kset],initial=0)) if len(kset) else 0.
        l=max(1,round(T*fs));aa=y[:-l]-y[:-l].mean(axis=0);bb=y[l:]-y[l:].mean(axis=0)
        ac=float(np.min(np.sum(aa*bb,axis=0)/np.maximum(np.sqrt(np.sum(aa*aa,axis=0)*np.sum(bb*bb,axis=0)),1e-12)))
        # Soft independent optical support; no accelerometer comparisons.
        sc=interval*(.65+.22*min(1,spectral)+.13*max(0,ac))
        return sc,chain,ms,ws,cover,interval,spectral,ac
    fits=[score(T) for T in periods];curve=np.array([v[0] for v in fits]);order=np.argsort(curve)[::-1]
    best=int(order[0]);sc,chain,ms,ws,cover,interval,spectral,ac=fits[best]
    ts=ticks[chain];direct=ms.count(1)
    result.update(score=float(sc),coverage=float(cover),interval_support=float(interval),spectral_support=float(spectral),autocorrelation=float(ac),direct_matches=direct,peaks=ts.tolist(),selected_multiple=ms,peak_weights=weights[chain].tolist())
    if len(ts)>=2:
        ds=np.diff(ts)/fs/np.asarray(ms)
        fit=weighted_median(ds,ws);mad=weighted_median(abs(ds-fit),ws)
        rate=60/fit
        result.update(dominant_interval_s=float(fit),interval_mad_s=float(mad),raw_candidate_bpm=float(rate),candidate_bpm=int(5*round(rate/5)))
        # Explicit ambiguity: compare distinct period modes, not adjacent bins.
        alt=next((int(k) for k in order[1:] if abs(bpms[k]-bpms[best])>=12),None)
        if alt is not None:
            result.update(alternate_bpm=int(bpms[alt]),alternate_ratio=float(curve[alt]/max(sc,1e-12)))
    if return_trace:result['period_trace']=(bpms,curve,z,ticks,weights)
    if direct<3 or sum(paired[chain])<3 or cover<.36 or sc<.16:
        result.update(candidate_bpm=None,reason='insufficient_support');return result
    # Experimental dominant-interval estimate only, even if support is higher.
    # Not a medically confirmed pulse. Mark close competing modes explicitly.
    boundary=best<=1 or best>=len(bpms)-2 or not 36<=result['raw_candidate_bpm']<=180
    ambiguous=result.get('alternate_ratio',0)>.83 or boundary
    result['boundary']=bool(boundary)
    higher=(sc>=.39 and spectral>=.12 and ac>=.30 and not ambiguous and direct>=5)
    result.update(reason='ambiguous' if ambiguous else 'dominant_interval',support='higher' if higher else 'weak')
    return result

def analyze(opt,acc,fs=50.,return_trace=False):
    r=dict(candidate_bpm=None,reason='window',research_only=True,paired=0,peaks=[])
    if not(300<=len(opt)<=1024 and len(acc)==len(opt) and 47<=fs<=53):return r
    raw=np.asarray(opt);hr=raw.astype(float,copy=True);acc=np.asarray(acc,float)
    if hr.shape!=(len(raw),2) or acc.shape!=(len(raw),3) or not np.isfinite(hr).all() or not np.isfinite(acc).all():
        r['reason']='invalid';return r
    if np.any(hr<12000) or np.any(hr>240000) or np.any(abs(acc)>4000):r['reason']='contact';return r
    dc=np.median(hr,axis=0)
    parts=np.array_split(np.arange(len(hr)),max(2,round(len(hr)/(fs*.5))))
    blocks=np.array([np.median(hr[a],axis=0) for a in parts])
    if np.any(np.ptp(blocks,axis=0)/dc>.07):r['reason']='contact_shift';return r
    # A moderate local transition need not invalidate the earlier stable data.
    # Exclude a block on either side of the discontinuity and select only by
    # length, not by rate or fit quality. Gross step/contact loss still fails.
    jumps=np.flatnonzero(np.any(abs(np.diff(blocks,axis=0))/dc>.015,axis=1))
    offset=0
    if len(jumps):
        bounds=[];lo=0
        for j in jumps:
            hi=int(parts[j][0])
            if hi>lo:bounds.append((lo,hi))
            lo=max(lo,int(parts[j+1][-1])+1)
        if len(hr)>lo:bounds.append((lo,len(hr)))
        if not bounds:r['reason']='contact_shift';return r
        lo,hi=max(bounds,key=lambda q:q[1]-q[0])
        if hi-lo<300:r['reason']='contact_shift';return r
        hr=hr[lo:hi];acc=acc[lo:hi];dc=np.median(hr,axis=0);offset=lo
    x=_band((hr/dc-1)*100,fs);y,pred,model,gain=correct(x,acc,fs)
    r=fit_period(y,fs,return_trace);r.update(model=model,gain=gain.tolist(),segment_offset=offset,segment_samples=len(hr))
    if return_trace:r['trace']=(x,y,pred)
    return r
