"""D7 experimental wrist HR only. No R/SpO2, no device use.
Each stage is optional; original D5b remains frozen.
"""
import numpy as np
from scipy import ndimage
from wrist_integrated_d5 import prepare, prepare_waveform, evaluate
from wrist_integrated_d5b import LOCKED_D5, LOCKED_D5B, refine

def motion_scale(x,pred,fs):
    """Calibrate an already cross-fitted motion predictor on neighboring
    blocks, not on the block being corrected. Avoid hard frequency notches.
    """
    n=len(x); ix=np.arange(n); width=round(2*fs); step=width//2
    out=np.zeros_like(x); total=np.zeros(n)
    for start in range(-step,n,step):
        lo=max(0,start); hi=min(n,start+width)
        block=ix[lo:hi]
        if len(block)<5:continue
        keep=(ix<lo-round(.2*fs))|(ix>=hi+round(.2*fs))
        w=np.exp(-.5*((ix[keep]-block.mean())/(3*fs))**2)
        a=pred[keep]; b=x[keep]
        energy=np.sum(w[:,None]*a*a,axis=0)
        # Regularize toward full existing correction, but allow removal
        # to contract in intervals where its calibrated gain is weak.
        ridge=.08*np.sum(w[:,None]*b*b,axis=0)
        scale=np.clip((np.sum(w[:,None]*a*b,axis=0)+ridge)/np.maximum(energy+ridge,1e-12),0.,1.)
        taper=np.maximum(.03,np.hanning(width)[block-start])
        out[block]+=taper[:,None]*pred[block]*scale
        total[block]+=taper
    return out/np.maximum(total[:,None],1e-12)

def alternate_motion(f,acc,strength=1.):
    if not f.get('data_valid'):return f
    off=f['segment_offset']; a=np.asarray(acc,float)[off:off+f['n']]
    p=motion_scale(f['x'],f['pred'],f['fs'])
    p=strength*p+(1-strength)*f['pred']
    y=f['x']-p
    return prepare_waveform(f['d3'],f['x'],y,p,a,f['fs'],off)

def lobe_prior(f):
    """Soft interval-count consistency across individual lobes, not a
    global target count. Downweight unusually long/short intervals and
    do not invent peak slots. A double-top lobe remains fractional."""
    bp=f['bpms']; T=f['Ts']; regs=f['regions']['regions']
    if len(regs)<5:return np.ones(len(bp))
    q=np.clip((.4+.6*f['morph'])*np.exp(-1.6*f['mo']**2),.08,1.)
    ticks=np.array([r['peak'] for r in regs])
    nw=np.array([r['weight'] for r in regs])
    elapsed=np.diff(ticks)/f['fs']
    ct=.5*(nw[:-1]+nw[1:])
    weights=np.array([np.mean(q[a:b+1]) for a,b in zip(ticks[:-1],ticks[1:])])
    # For a period to fit, actual elapsed time should match observed
    # fractional number of peaks. Narrow isolated shoulders cannot create
    # a high score solely by accumulating count.
    error=(elapsed[:,None]/T-ct[:,None])/np.maximum(ct[:,None],1)
    compatibility=np.exp(-.5*(error/.27)**2)
    score=np.sum(weights[:,None]*compatibility,axis=0)/max(weights.sum(),1e-9)
    return 1.+.40*score

def local_prior(f):
    """Two disjoint optical blocks. Evaluate repeatability at each trial
    period and downweight unreliable time rather than splicing signals."""
    n=f['n'];fs=f['fs']; y=f['y']; q=np.clip((.4+.6*f['morph'])*np.exp(-1.6*f['mo']**2),.08,1.)
    scores=[];weights=[]
    for indices in np.array_split(np.arange(n),2 if n<750 else 3):
        a,b=int(indices[0]),int(indices[-1]+1)
        yy=y[a:b]; qq=q[a:b]; E=[]
        for T in f['Ts']:
            lag=round(T*fs)
            # Need at least 2 real observed cycles in the interval.
            if len(yy)<2*lag+1:E.append(0);continue
            aa=yy[:-lag];bb=yy[lag:];w=np.sqrt(qq[:-lag]*qq[lag:])
            aa=aa-np.average(aa,axis=0,weights=w);bb=bb-np.average(bb,axis=0,weights=w)
            aa=aa*np.sqrt(w[:,None]);bb=bb*np.sqrt(w[:,None])
            r=np.sum(aa*bb,axis=0)/np.maximum(np.sqrt(np.sum(aa*aa,axis=0)*np.sum(bb*bb,axis=0)),1e-12)
            E.append(max(0,float(np.min(r))))
        scores.append(E);weights.append(float(np.mean(qq)))
    v=np.array(scores);w=np.array(weights)
    # Both segments need some recurrence for a strong bonus; one good
    # fragment can contribute modest support, but cannot dominate.
    score=.65*np.average(v,axis=0,weights=w)+.35*np.min(v,axis=0)
    return 1.+.65*score

def baseline(f):
    return refine(f,evaluate(f,**LOCKED_D5),LOCKED_D5,LOCKED_D5B)

def run_stage(f,shape=False,soft=False,local=False,shape_strength=1.,local_strength=1.,rescue=.22):
    if not f.get('data_valid'):return baseline(f)
    prior=np.ones(len(f['bpms']))
    if shape:prior*=1.+shape_strength*(lobe_prior(f)-1.)
    if local:prior*=1.+local_strength*(local_prior(f)-1.)
    cfg=dict(LOCKED_D5)
    old=refine(f,evaluate(f,period_prior=prior,**cfg),cfg,LOCKED_D5B)
    if not soft or old.get('candidate_bpm') is not None:return old
    if old.get('reason')!='weak_spacing':return old
    if old.get('score',0)<rescue:return old
    # Agreement is complementary evidence, not independent ground truth.
    # Do not waive contact, paired-peak, elapsed-time or graph-coverage checks.
    r=old.get('interval_rate');c=old.get('count')
    if r is None or c is None or abs(r-c)>max(7.,.13*r):return old
    if (old['coverage']<.65 or old['direct_matches']<5 or old['paired']<5 or
        old['interval_eff_s']<4.5 or old['shape_rel']<.35 or old['spectrum']<.09):return old
    cfg['threshold']=rescue
    new=evaluate(f,period_prior=prior,**cfg)
    if new.get('candidate_bpm') is None:return old
    new.update(support='weak',reason='consensus_rescue',research_only=True)
    return new

def stages(o,a,fs=50.):
    f=prepare(o,a,fs);g=alternate_motion(f,a)
    return dict(base=baseline(f),motion=baseline(g),
                shape=run_stage(g,shape=True),
                rescue=run_stage(g,shape=True,soft=True),
                local=run_stage(g,shape=True,soft=True,local=True))

# Frozen candidate selected on synthetic development rows only.
# Rescue and lobe-prior variants remain explicit experiments, not default.
def analyze(o,a,fs=50.):
    f=prepare(o,a,fs)
    return run_stage(alternate_motion(f,a),local=True)
