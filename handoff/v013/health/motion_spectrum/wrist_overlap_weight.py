"""D4 experimental fractional weight for overlapping optical peaks.

An extra weight denotes shape evidence, NOT a fractional physiological beat,
medical confidence or reconstructed pulse. The raw oxygen channel is unchanged.
"""
import numpy as np
from scipy import signal, optimize
from wrist_fuzzy_period import analyze as d3_analyze
from wrist_peak_correction import _mad

def pulse(t,c,left,right):
    return np.exp(-.5*((t-c)/np.where(t<c,left,right))**2)

def _fit_shape(t,y,model):
    # Shared timing/shape, channel-specific amplitude and constant baseline.
    # Data scaled independently only for model fitting; never used for R.
    base=y-y.mean(axis=0);energy=np.maximum(np.sum(base**2),1e-12)
    def template(v):
        c,l,r,delay,ratio,w=v
        return pulse(t,c,l,r)+ratio*pulse(t,c+delay,w,w)
    def project(v):
        sh=template(v);s=sh-sh.mean()
        scale=np.maximum(0,s@base/max(np.sum(s*s),1e-12))
        return base-s[:,None]*scale[None,:]
    # Single beat allows a wide asymmetric pulse and sub-peak (dicrotic).
    # Double beat requires larger separation and non-negligible second pulse.
    if model=='one':
        dlo,dhi=.07,.275;alo,ahi=0.,.60
    else:
        dlo,dhi=.30,.85;alo,ahi=.24,1.65
    peak=float(t[np.argmax(y.mean(axis=1))]);duration=float(t[-1]-t[0])
    lower=[t[0]-.04,.045,.045,dlo,alo,.045]
    upper=[t[-1]-.03,.40,.40,min(dhi,duration+.10),ahi,.30 if model=='two' else .19]
    if upper[3]<=lower[3]:return None
    candidates=[]
    for delay in ([.15,.24] if model=='one' else [.34,.50,.67]):
        for center in (peak,peak-delay):
            v=np.array([center,.13,.17,delay,.30 if model=='one' else .75,.13])
            v=np.clip(v,np.array(lower)+1e-5,np.array(upper)-1e-5)
            r=optimize.least_squares(lambda a:project(a).ravel(),v,bounds=(lower,upper),max_nfev=45,ftol=2e-5,xtol=2e-5,gtol=2e-5)
            err=float(np.sum(r.fun*r.fun))
            c,l,rw,de,ra,w=r.x
            # A model with its second center beyond the observed window does
            # not count as identifying a second pulse.
            if model=='two' and (c<t[0] or c+de>t[-1]):continue
            candidates.append((err,r.x))
    if not candidates:return None
    err,v=min(candidates,key=lambda q:q[0])
    sh=template(v);s=sh-sh.mean();gain=np.maximum(0,s@base/max(np.sum(s*s),1e-12));fit=y.mean(axis=0)+s[:,None]*gain[None,:]
    return dict(error=err,normalized_error=err/energy,params=v.tolist(),fit=fit)

def fit_cluster(t,opt,trace=False):
    """Compare one beat (with shoulder) with two overlapping beats."""
    t=np.asarray(t,float);v=np.asarray(opt,float)
    result=dict(weight=1.,extra=0.,reason='one_or_unresolved')
    if len(t)<24 or v.shape!=(len(t),2) or not np.isfinite(v).all() or np.any(np.diff(t)<=0):return result
    t=t-t[0]
    if t[-1]<.39:return result
    scale=np.ptp(v,axis=0)
    if min(scale)<.002:return result
    y=(v-v[0])/scale
    corr=float(np.corrcoef(y.T)[0,1]);result['channel_corr']=corr
    if not np.isfinite(corr) or corr<.25:return result
    one=_fit_shape(t,y,'one');two=_fit_shape(t,y,'two')
    if one is None or two is None:return result
    e1,e2=one['normalized_error'],two['normalized_error']
    rel=(e1-e2)/max(e1,1e-9);absolute=e1-e2
    c,l,r,sep,ratio,w=two['params']
    # Continuous model evidence; no hard count of a shallow shoulder as beat.
    # Strong fit gain, observable separated centers and similar amplitudes in
    # both channels permit a larger fractional bonus. A boundary overlap with
    # plausible dicrotic delay is discounted.
    improve=np.clip((rel-.10)/.65,0,1)
    effect=np.clip((absolute-.002)/.025,0,1)
    sep_conf=np.clip((sep-.30)/.12,0,1)
    amp_conf=np.clip((min(ratio,1/max(ratio,1e-9))-.24)/.36,0,1)
    corr_conf=np.clip((corr-.25)/.45,0,1)
    # Double model must be sufficiently explanatory, not merely less poor.
    fit_conf=np.clip((.38-e2)/.28,0,1)
    extra=float(improve*effect*(.35+.65*sep_conf)*amp_conf*corr_conf*fit_conf)
    result.update(extra=extra,weight=1+extra,reason='fractional_overlap' if extra>.03 else 'one_or_unresolved',
                  relative_gain=float(rel),absolute_gain=float(absolute),one_error=float(e1),two_error=float(e2),separation_s=float(sep),amplitude_ratio=float(ratio),centers=[float(c),float(c+sep)])
    if trace:result['fits']=(y,one['fit'],two['fit'])
    return result

def lobes(y,fs):
    """Positive regions of jointly normalized corrected optical waveform.
    A resolved valley below local baseline separates two regions. A continuous
    broad region can gain fractional weight; avoid double counting shoulders.
    """
    y=np.asarray(y,float);n=len(y)
    scale=np.maximum(_mad(y),.002)
    v=y/scale
    f=signal.savgol_filter(np.mean(v,axis=1),5,2)
    above=f>.12
    regions=[];cur=None
    for i,on in enumerate(above):
        if on and cur is None:cur=i
        if cur is not None and (not on or i==n-1):
            end=i if not on else i+1
            if end-cur>=max(4,round(.10*fs)) and cur>0 and end<n:regions.append((cur,end))
            cur=None
    out=[]
    for a,b in regions:
        peak=a+int(np.argmax(f[a:b]))
        if f[peak]<.32:continue
        if np.any(np.max(y[a:b],axis=0)<np.maximum(.0015,.16*_mad(y))):continue
        # Require broadly same-signed, time-correlated peak shapes.
        lo=max(0,a-round(.08*fs));hi=min(n,b+round(.08*fs))
        cc=np.corrcoef(y[lo:hi].T)[0,1]
        if not np.isfinite(cc) or cc<.15:continue
        out.append((a,b,peak,lo,hi))
    return out

def weighted_count(y,fs):
    regions=lobes(y,fs);out=[]
    for a,b,k,lo,hi in regions:
        d=fit_cluster(np.arange(hi-lo)/fs,y[lo:hi]) if b-a>=round(.32*fs) else dict(weight=1.,extra=0.,reason='narrow')
        d.update(start=int(a),end=int(b),peak=int(k))
        out.append(d)
    if len(out)<4:return dict(regions=out,raw_rate=None,weighted_rate=None,reason='few_lobes')
    span=(out[-1]['peak']-out[0]['peak'])/fs
    if span<3:return dict(regions=out,raw_rate=None,weighted_rate=None,reason='short_span')
    weights=np.array([r['weight'] for r in out])
    # Count only time spanned by observed peak centers, endpoint half weights.
    raw_rate=60*(len(out)-1)/span
    weighted_rate=60*(np.sum(weights)-.5*(weights[0]+weights[-1]))/span
    return dict(regions=out,raw_rate=float(raw_rate),weighted_rate=float(weighted_rate),fractional_bonus=float(np.sum(weights-1)),span_s=float(span),reason='shape_rate_only')

def analyze(opt,acc,fs=50.,return_trace=False):
    d=d3_analyze(opt,acc,fs,True)
    if 'trace' not in d:return dict(interval_candidate=None,weighted_rate=None,reason=d['reason'],research_only=True)
    x,y,pred=d.pop('trace');d.pop('period_trace',None)
    r=weighted_count(y,fs);r.update(interval_candidate=d.get('candidate_bpm'),interval_reason=d.get('reason'),interval_support=d.get('support'),
        segment_offset=d.get('segment_offset',0),segment_samples=len(y),research_only=True)
    if r['weighted_rate'] is not None and r['interval_candidate'] is not None:
        r['agreement']=abs(r['weighted_rate']-r['interval_candidate'])<=max(10,.20*r['interval_candidate'])
    else:r['agreement']=False
    if return_trace:r['trace']=(x,y,pred)
    return r
