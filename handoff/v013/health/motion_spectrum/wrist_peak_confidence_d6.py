"""D6 offline HR-only candidate estimator: event-level soft credibility.

No synthetic beats, no modification of raw optical inputs or R. The weights
are heuristic evidence scores, not calibrated probabilities or medical HR.
"""
import numpy as np
from wrist_integrated_d5 import prepare, evaluate
from wrist_integrated_d5b import LOCKED_D5, LOCKED_D5B, refine
from wrist_peak_correction import _mad


def features(f):
    if not f.get('data_valid') or not len(f['ticks']):
        return np.empty((0, 5))
    y=f['y']; t=f['ticks']; fs=f['fs']; n=len(y)
    paired=f['paired']; half=max(3,round(.18*fs)); scale=np.maximum(_mad(y),.0015)
    patches=[]; rows=[]
    for k in t:
        z=y[np.clip(np.arange(k-half,k+half+1),0,n-1)]/scale
        left=z[:half+1].min(axis=0);right=z[half:].min(axis=0)
        a=np.maximum(0,z[half]-np.maximum(left,right))
        # A small pulse in both channels is not automatically spurious. The
        # normalized channel balance and shape matter, not absolute peak height.
        balance=float(np.sqrt(min(a)/max(max(a),1e-9)))
        v=z-z.mean(axis=0);v/=np.maximum(np.linalg.norm(v,axis=0),1e-9)
        corr=float(np.clip((np.sum(v[:,0]*v[:,1])+.15)/1.15,0,1))
        # Narrow isolated impulsive features receive less weight. Broad or
        # double-lobed pulses are not penalized merely for their width.
        j=np.mean(z-np.minimum(left,right),axis=1);h=max(j[half],1e-9)
        width=np.sum(j>=.5*h)/fs
        width_q=float(np.clip(width/.12,.20,1))
        motion=float(np.mean(f['mo'][max(0,k-half):min(n,k+half+1)]))
        rows.append((balance,corr,width_q,motion));patches.append(v)
    patches=np.array(patches);rows=np.array(rows)
    repeat=[]
    for i,k in enumerate(t):
        eligible=np.flatnonzero((abs(t-k)>=.30*fs)&(abs(t-k)<=5*fs)&paired)
        if not len(eligible): repeat.append(.5);continue
        v=np.clip(np.mean(np.sum(patches[i]*patches[eligible],axis=1),axis=1),0,1)
        # Multiple recurrent analogous shapes support a peak; one coincidentally
        # similar neighbor does not prove it is physiological.
        repeat.append(float(np.mean(np.sort(v)[-min(3,len(v)):])))
    return np.c_[rows,np.array(repeat)]


def peak_weights(f,feat,softness=.8,motion=.8):
    if not len(feat):return np.array([])
    balance,corr,width,mo,repeat=feat.T
    optical=(.30+.70*corr)*(.45+.55*balance)*(.60+.40*repeat)*(.65+.35*width)
    optical*=np.where(f['paired'],1.,.55)
    # The residual motion correlation is a soft factor only. Even low weights
    # remain nonzero, permitting an observed weak peak in a coherent sequence.
    v=np.clip(optical*np.exp(-motion*mo**2),.10,1.)
    return np.clip(v**softness,.10,1.)


def reweight(f, p):
    """Reweight graph endpoints and skipped observations, leaving elapsed time alone."""
    out=f.copy();out['w0']=f['w0']*p
    ed=f['edges'];i=ed[:,0].astype(int);j=ed[:,1].astype(int)
    skipped=np.r_[0,np.cumsum(p)][j]-np.r_[0,np.cumsum(p)][i+1]
    # D5's fixed skipped-peak penalty becomes the total credibility of skipped
    # candidates. A suspect peak isn't as costly to skip as a convincing one.
    compensation=.75**(skipped-(j-i-1))
    out['eamp']=f['eamp']*np.sqrt(p[i]*p[j])*compensation
    regs=[];ticks=f['ticks'];fs=f['fs']
    for v in f['regions']['regions']:
        k=int(v['peak']);near=int(np.argmin(abs(ticks-k)))
        c=float(p[near]) if abs(ticks[near]-k)<=.16*fs else .25
        r=v.copy();r['credibility']=c;r['extra']=v['extra']*c
        r['weight']=v['weight']*c;regs.append(r)
    out['regions']={**f['regions'],'regions':regs}
    return out


def relative_weights(f,feat,softness=.7,motion=.8,cut=.75):
    """Only unusually suspect events lose weight; uniform weak pulses retain
    their relative support. Absolute signal checks still run in D3/D5."""
    a=peak_weights(f,feat,1.,motion)
    paired=f['paired'];ref=np.quantile(a[paired],.8) if np.any(paired) else np.quantile(a,.8)
    scale=max(float(ref),.25)*cut
    p=np.clip((a/max(scale,1e-9))**softness,.10,1.)
    return p*np.where(paired,1.,.65)


def candidate(f,feat=None,softness=.8,motion=.8,threshold=.22,overlap=True,mode='absolute',cut=.75):
    if not f.get('data_valid') or len(f['ticks'])<5:
        return evaluate(f,**LOCKED_D5)
    if feat is None:feat=features(f)
    p=relative_weights(f,feat,softness,motion,cut) if mode=='relative' else peak_weights(f,feat,softness,motion)
    g=reweight(f,p)
    cfg={**LOCKED_D5,'threshold':threshold}
    r=evaluate(g,**cfg)
    # Retain D5b's overlap hypothesis only if weighted lobe evidence supports
    # it; D5b's unweighted count must not resurrect a rejected artifact.
    original=r.copy()
    if overlap:
        rr=refine(g,r,cfg,LOCKED_D5B)
        rate=rr.get('candidate_bpm');count=r.get('count')
        if rr.get('arbitration')=='shape_statistical' and rate is not None and count is not None and abs(count-rate)<=max(10,.20*rate):
            r=rr
    r['peak_confidence_mean']=float(np.mean(p));r['suspect_peaks']=int(np.sum(p<.5));r['peak_ticks']=f['ticks'].tolist();r['peak_confidence']=p.tolist()
    r['unrefined_candidate']=original.get('candidate_bpm')
    r['research_only']=True
    return r


LOCKED_D6=dict(softness=.7,motion=.8,threshold=.24,overlap=True)
LOCKED_D6_RELATIVE=dict(mode='relative',softness=.7,motion=0.,threshold=.26,cut=.7,overlap=True)


def analyze(opt,acc,fs=50.):
    return candidate(prepare(opt,acc,fs),**LOCKED_D6)
