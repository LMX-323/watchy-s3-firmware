"""D5 integrated research-only HR estimator.
Soft residual-motion reliability, observed peak spacing, fractional lobe counts.
No clinical output, no raw R/SpO2 modification, no hard motion veto.
"""
import numpy as np
from scipy import ndimage, signal
from wrist_fuzzy_period import analyze as d3_analyze, observed, weighted_median
from wrist_peak_correction import _band, _mad, _spectrum
from wrist_overlap_weight import weighted_count

def _sliding_corr(x,z,L):
    # Local correlation, using a moving window and robustly bounded values.
    x=np.clip(x,-5*np.maximum(_mad(x),1e-5),5*np.maximum(_mad(x),1e-5))
    z=np.clip(z,-5*np.maximum(_mad(z),1e-5),5*np.maximum(_mad(z),1e-5))
    ux=ndimage.uniform_filter1d(x,L,axis=0,mode='nearest')
    uz=ndimage.uniform_filter1d(z,L,axis=0,mode='nearest')
    vx=np.maximum(ndimage.uniform_filter1d(x*x,L,axis=0,mode='nearest')-ux*ux,1e-12)
    vz=np.maximum(ndimage.uniform_filter1d(z*z,L,axis=0,mode='nearest')-uz*uz,1e-12)
    out=np.empty((len(x),x.shape[1],z.shape[1]))
    for i in range(x.shape[1]):
        for j in range(z.shape[1]):
            cov=ndimage.uniform_filter1d(x[:,i]*z[:,j],L,mode='nearest')-ux[:,i]*uz[:,j]
            out[:,i,j]=np.clip(cov/np.sqrt(vx[:,i]*vz[:,j]),-1,1)
    return out

def reliability(y,acc,fs):
    n=len(y); L=max(25,round(2.7*fs)|1)
    a=acc-np.median(acc,axis=0)
    z=_band(np.c_[acc,np.linalg.norm(acc,axis=1),a*a/100.],fs)
    # Correlation of the residual optical waveform with motion features, not
    # the motion magnitude as a cutoff. Weak accelerometer axes are weighted
    # smoothly toward zero to avoid incidental correlation at rest.
    power=np.sqrt(np.maximum(ndimage.uniform_filter1d(z*z,L,axis=0,mode='nearest'),0))
    strength=power/(power+8.)
    c=np.zeros(n)
    for lag in (-round(.08*fs),0,round(.08*fs)):
        j=np.clip(np.arange(n)+lag,0,n-1);r=_sliding_corr(y,z[j],L)
        # Agreement between both channels is evidence of residual motion;
        # one correlated channel alone contributes less.
        v=np.sqrt(np.abs(r[:,0])*np.abs(r[:,1]))*strength[j]
        c=np.maximum(c,np.max(v,axis=1))
    corr=_sliding_corr(y,y,L)[:,0,1]
    morph=np.clip((corr+.15)/1.15,.15,1.)
    c=ndimage.gaussian_filter1d(c,.15*fs)
    morph=ndimage.gaussian_filter1d(morph,.15*fs)
    return c,morph

def prepare(opt,acc,fs):
    """Cache expensive signal processing and the unweighted peak graph."""
    d=d3_analyze(opt,acc,fs,True)
    if 'trace' not in d:return dict(reason=d['reason'],data_valid=False)
    x,y,pred=d.pop('trace');d.pop('period_trace',None)
    off=d.get('segment_offset',0);acc=np.asarray(acc,float)[off:off+len(y)]
    return prepare_waveform(d,x,y,pred,acc,fs,off)

def prepare_waveform(d,x,y,pred,acc,fs,off=0):
    # Features from an already validated contiguous HR-only waveform.
    mo,shape=reliability(y,acc,fs)
    pk,z=observed(y,fs);ticks=np.array([p[0] for p in pk],int);w0=np.array([p[1] for p in pk],float);paired=np.array([p[2] for p in pk],bool)
    regions=weighted_count(y,fs)
    f=np.arange(.60,3.01,.025);sp,amp=_spectrum(y,fs,f)
    phase=np.real(sp[:,0]*np.conj(sp[:,1]))/np.maximum(abs(sp[:,0]*sp[:,1]),1e-12)
    power=amp**2/(2*np.maximum(np.mean(y*y,axis=0),1e-12))
    joint=np.sqrt(power[:,0]*power[:,1])*np.maximum(phase,0)
    bpms=np.arange(36.,181.);Ts=60/bpms
    # Precompute weighted-primary edge compatibility and optical period score.
    ed=[];eamp=[];half=round(.16*fs)
    for i,a in enumerate(ticks):
        for j in range(i+1,min(len(ticks),i+5)):
            dt=(ticks[j]-a)/fs
            if dt>5:break
            A=y[max(0,a-half):a+half+1];b=ticks[j];B=y[max(0,b-half):b+half+1];morph=0.
            if len(A)==len(B):
                A=A-A.mean(axis=0);B=B-B.mean(axis=0)
                morph=float(max(0,np.mean(np.sum(A*B,axis=0)/np.maximum(np.sqrt(np.sum(A*A,axis=0)*np.sum(B*B,axis=0)),1e-12))))
            ed.append((i,j,dt));eamp.append(np.sqrt(w0[i]*w0[j])*(.75**(j-i-1))*(.65+.35*morph))
    ed=np.array(ed,float).reshape(-1,3);eamp=np.array(eamp)
    m=np.rint(ed[:,2,None]/Ts[None,:]).astype(int) if len(ed) else np.zeros((0,len(Ts)),int)
    err=abs(ed[:,2,None]/np.maximum(m,1)/Ts-1) if len(ed) else np.zeros((0,len(Ts)))
    compat=np.where((m>=1)&(m<=3)&(err<=.30),np.exp(-.5*(err/.15)**2)*np.array([0,1,.42,.18])[np.clip(m,0,3)],0)
    spec=[];ac=[]
    for T in Ts:
        near=abs(f-1/T)<=max(.075,fs/len(y));spec.append(float(np.max(joint[near],initial=0)))
        lag=max(1,round(T*fs));a=y[:-lag]-y[:-lag].mean(axis=0);b=y[lag:]-y[lag:].mean(axis=0)
        ac.append(float(np.min(np.sum(a*b,axis=0)/np.maximum(np.sqrt(np.sum(a*a,axis=0)*np.sum(b*b,axis=0)),1e-12))))
    return dict(data_valid=True,reason='prepared',n=len(y),fs=fs,segment_offset=off,d3=d,regions=regions,y=y,pred=pred,x=x,mo=mo,morph=shape,ticks=ticks,w0=w0,paired=paired,edges=ed,eamp=eamp,m=m,compat=compat,bpms=bpms,Ts=Ts,spec=np.array(spec),ac=np.array(ac),f=f,joint=joint)

def weighted_counts(feat,q):
    regs=feat['regions']['regions'];fs=feat['fs']
    if len(regs)<4:return dict(count=None,raw=None,eff_s=0.,shape_rel=0.,bonus=0.)
    k=np.array([r['peak'] for r in regs],int);w=np.array([r['weight'] for r in regs])
    qedge=np.array([np.mean(q[a:b+1]) for a,b in zip(k[:-1],k[1:])])
    # Count and real elapsed time use the SAME weights. This is an approximate
    # quality-weighted mean frequency, not down-counting unreliable intervals.
    dt=np.diff(k)/fs;ct=.5*(w[:-1]+w[1:]);eff=float(np.sum(qedge*dt));v=float(60*np.sum(qedge*ct)/eff) if eff>0 else None
    raw=float(60*np.sum(qedge)/eff) if eff>0 else None
    # Consistency of local intervals and how many visible lobes support extra count.
    local=60*ct/dt;med=weighted_median(local,qedge);spread=weighted_median(abs(local-med),qedge)
    rel=float(np.clip(1-spread/max(1,med),0,1)*min(1,eff/6))
    bonus=float(np.sum(w-1))
    return dict(count=v,raw=raw,eff_s=eff,shape_rel=rel,bonus=bonus,count_spread=float(spread),n_lobes=len(regs))

def evaluate(feat,strength=1.6,blend=0.,threshold=.26,agree=18.,support_threshold=.30,trace=False,period_prior=None):
    r=dict(candidate_bpm=None,reason='window',research_only=True,support='none')
    if not feat.get('data_valid'):r['reason']=feat['reason'];return r
    n=feat['n'];fs=feat['fs'];ticks=feat['ticks'];p=feat['paired'];w=feat['w0'];bpms=feat['bpms'];Ts=feat['Ts']
    mo=feat['mo'];morph=feat['morph']
    # Soft weights. No gate based on a magnitude or motion frequency.
    q=np.clip((.40+.60*morph)*np.exp(-strength*mo*mo),.08,1)
    count=weighted_counts(feat,q);r.update(count)
    if len(ticks)<5 or np.sum(p)<2 or len(feat['edges'])==0:
        r['reason']='few_observed_peaks';return r
    ed=feat['edges'];base=feat['eamp'];comp=feat['compat'];mm=feat['m']
    i0=ed[:,0].astype(int);j0=ed[:,1].astype(int);wq=w*q[ticks]
    ew=base*np.sqrt(q[ticks[i0]]*q[ticks[j0]])
    # Precompute weighted elapsed time to normalize the graph support.
    Q=np.r_[0,np.cumsum(q)]
    curves=[];fits=[]
    for k,T in enumerate(Ts):
        best=np.zeros(len(ticks));parent=np.full(len(ticks),-1);mult=np.zeros(len(ticks),int);sw=np.zeros(len(ticks))
        ek=ew*comp[:,k]
        for h,(i,j) in enumerate(zip(i0,j0)):
            v=ek[h]
            if v<.07:continue
            t=best[i]+v
            if t>best[j]:best[j]=t;parent[j]=i;mult[j]=mm[h,k];sw[j]=v
        j=int(np.argmax(best));chain=[j];m=[];ww=[]
        while parent[j]>=0:m.append(int(mult[j]));ww.append(float(sw[j]));j=int(parent[j]);chain.append(j)
        chain=chain[::-1];m=m[::-1];ww=ww[::-1];ts=ticks[chain];direct=m.count(1)
        if len(ts)<2:curves.append(0.);fits.append((chain,m,ww,0.,0.,0));continue
        cover=(ts[-1]-ts[0])/(n-1)
        eff=(Q[ts[-1]+1]-Q[ts[0]])/fs
        expected=max(1,eff/T)
        interval=min(1,float(sum(ww)/expected))
        interval*=np.sqrt(max(0,cover))*min(1,direct/4)*min(1,sum(p[chain])/3)
        inside=(ticks>=ts[0])&(ticks<=ts[-1]);retained=float(sum(wq[chain])/max(sum(wq[inside]),1e-9))
        interval*=.45+.55*retained
        sc=interval*(.65+.22*min(1,feat['spec'][k])+.13*max(0,feat['ac'][k]))
        # If effectively little credible time was seen, retain uncertainty.
        sc*=min(1,eff/4)
        curves.append(sc);fits.append((chain,m,ww,cover,eff,direct))
    curve=np.array(curves);raw_best=int(np.argmax(curve));prior=np.zeros(len(curve))
    if count.get('count') is not None and 35<=count['count']<=185 and count['eff_s']>=3:
        # Fractional count is independent evidence, not a hard constraint;
        # increase its influence only if credible overlap shapes were seen.
        uncertainty=max(10.,.16*count['count'],.60*count['count_spread'])
        prior=np.exp(-.5*((bpms-count['count'])/uncertainty)**2)*count['shape_rel']
        strength_count=blend*min(1,.30+count['bonus']/4)
    else:strength_count=0.
    # Multiplicative soft support cannot create a candidate from a flat
    # optical period profile. Separately admit a count-based candidate only
    # when many high-quality overlapping lobes were observed and the interval
    # method shows the expected approximate harmonic.
    fused=curve*(1+strength_count*prior)
    if period_prior is not None:
        pp=np.asarray(period_prior,float)
        if pp.shape!=fused.shape or not np.isfinite(pp).all() or np.any(pp<=0):
            raise ValueError('invalid period prior')
        fused=fused*pp
    k=int(np.argmax(fused));chain,m,ww,cover,eff,direct=fits[k];ts=ticks[chain]
    score=float(curve[k]);rate=None
    if len(ts)>=2:
        ds=np.diff(ts)/fs/np.asarray(m);per=weighted_median(ds,ww);rate=60/per
    r.update(interval_rate=rate,score=score,coverage=float(cover),interval_eff_s=float(eff),direct_matches=direct,
             paired=int(sum(p[chain])),peaks=ts.tolist(),quality_mean=float(q.mean()),d3_candidate=feat['d3'].get('candidate_bpm'),
             spectrum=float(feat['spec'][k]),autocorrelation=float(feat['ac'][k]))
    if rate is None or not 35<=rate<=185 or score<threshold or direct<3 or sum(p[chain])<3 or cover<.36 or eff<3:
        r['reason']='weak_spacing'
        if trace:r['trace']=(q,curve,fused)
        return r
    alt=next((int(j) for j in np.argsort(fused)[::-1] if abs(bpms[j]-bpms[k])>=12),None)
    ambiguity=(alt is not None and fused[alt]>.83*fused[k]) or k<=1 or k>=len(bpms)-2
    if alt is not None:r.update(alternate_bpm=int(bpms[alt]),alternate_ratio=float(fused[alt]/max(fused[k],1e-9)))
    # Keep D3-like interval candidate unless independent fractional count and
    # interval rate are compatible, in which case precision is deliberately coarse.
    c=count.get('count');agrees=c is not None and abs(c-rate)<=max(10.,agree/100*rate)
    if agrees:
        # Count is useful but may include false lobes; conservative soft blend.
        a=blend*count['shape_rel'];estimate=(1-a)*rate+a*c
    elif c is not None and 1.65<=c/rate<=2.35 and count['bonus']>=2.5 and count['shape_rel']>=.55:
        # A genuine overlap sequence may yield a half-rate interval mode.
        kk=int(np.argmin(abs(bpms-c)))
        if curve[kk]>=.55*curve[k]:
            estimate=.75*c+.25*bpms[kk];ambiguity=True
        else:estimate=rate
    else:estimate=rate
    r.update(candidate_bpm=int(5*round(estimate/5)),agreement=bool(agrees),reason='ambiguous' if ambiguity or not agrees else 'consistent_statistics')
    higher=(score>=support_threshold and r['spectrum']>=.10 and r['autocorrelation']>=.28 and direct>=5 and eff>=4 and agrees and not ambiguity)
    r['support']='higher' if higher else 'weak'
    if trace:r['trace']=(q,curve,fused)
    return r

def analyze(opt,acc,fs=50.,**kwargs):
    return evaluate(prepare(opt,acc,fs),**kwargs)
