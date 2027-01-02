"""D5b research-only overlap arbitration, developed after D5 holdout diagnostics.
No use of reference-specific expected heart rates.
"""
import numpy as np
from wrist_integrated_d5 import evaluate

def alternative_rates(f,strength,gamma):
    q=np.clip((.40+.60*f['morph'])*np.exp(-strength*f['mo']**2),.08,1)
    fs=f['fs'];regs=f['regions']['regions'];ticks=f['ticks'];paired=f['paired']
    out=dict(count_boost=None,observed_rate=None,bonus_ratio=0.,strong_overlap=0,eff_s=0.)
    if len(regs)>=4:
        k=np.array([v['peak'] for v in regs]);extra=np.array([v['extra'] for v in regs])
        qedge=np.array([np.mean(q[a:b+1]) for a,b in zip(k[:-1],k[1:])])
        dt=np.diff(k)/fs;ct=1+np.power(extra,gamma);num=.5*(ct[:-1]+ct[1:]);eff=np.sum(qedge*dt)
        out.update(count_boost=float(60*np.sum(qedge*num)/eff),bonus_ratio=float(np.mean(extra)),strong_overlap=int(np.sum(extra>=.36)),eff_s=float(eff))
    if len(ticks)>=5:
        # Single-channel candidates count as only a fractional observation;
        # quality-weighted time used consistently, without producing missing beats.
        w=np.where(paired,1.,.35)
        qe=np.array([np.mean(q[a:b+1]) for a,b in zip(ticks[:-1],ticks[1:])]);dt=np.diff(ticks)/fs
        eff=np.sum(qe*dt)
        if eff>0:out['observed_rate']=float(60*np.sum(qe*.5*(w[:-1]+w[1:]))/eff)
    return out

def refine(f,base,cfg,params):
    r=base.copy()
    if not f.get('data_valid'):return r
    a=alternative_rates(f,cfg['strength'],params['gamma']);r.update(a)
    c=a['count_boost'];o=a['observed_rate'];interval=base.get('interval_rate')
    if c is None or o is None or interval is None or not 35<=c<=180:return r
    if a['eff_s']<4.5 or a['strong_overlap']<2 or a['bonus_ratio']<params['min_bonus']:return r
    if c<1.28*interval or c>2.5*interval:return r
    if base.get('score',0)<.12 or base.get('paired',0)<3:return r
    # Require a recurrent broad-cluster pattern and some support from direct
    # observed-peak rate; do not raise a candidate merely to a preferred HR.
    corroborated=abs(c-o)<=max(10,params['tolerance']*c)
    if not corroborated and a['strong_overlap']<4:return r
    target=.78*c+.22*o if corroborated else c
    if not 36<=target<=180:return r
    r.update(candidate_bpm=int(5*round(target/5)),support='weak',reason='overlap_count_hypothesis',arbitration='shape_statistical',agreement=corroborated)
    return r

# Frozen from the synthetic development data only; holdout results never
# change these values. Both rates remain experimental, not medical outputs.
LOCKED_D5=dict(strength=1.6,blend=0.,threshold=.26,support_threshold=.30)
LOCKED_D5B=dict(gamma=.45,min_bonus=.24,tolerance=.14)
def analyze(opt,acc,fs=50.):
    from wrist_integrated_d5 import prepare,evaluate
    f=prepare(opt,acc,fs)
    return refine(f,evaluate(f,**LOCKED_D5),LOCKED_D5,LOCKED_D5B)
