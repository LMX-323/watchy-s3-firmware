"""D5c: local windows as optional weak average-rate corroboration.
Only the corrected optical waveform is reused; no stitching across missing
samples, no target rate, and no extra motion veto.
"""
import numpy as np
from wrist_fuzzy_period import fit_period
from wrist_integrated_d5b import LOCKED_D5,LOCKED_D5B

def local_features(f):
    if not f.get('data_valid'):return []
    y=f['y'];n=len(y);fs=f['fs'];q=np.clip((.4+.6*f['morph'])*np.exp(-LOCKED_D5['strength']*f['mo']**2),.08,1)
    if n<round(9*fs):return []
    # Predefined windows chosen by time, not by desired BPM.
    windows=[];L=round(7*fs);step=round(2.5*fs)
    for start in sorted(set(list(range(0,n-L+1,step))+[n-L])):
        end=start+L;d=fit_period(y[start:end],fs)
        rate=d.get('candidate_bpm')
        if rate is None or d.get('reason')=='ambiguous':continue
        regs=[r for r in f['regions']['regions'] if start<=r['peak']<end]
        if len(regs)<4:continue
        ticks=np.array([r['peak'] for r in regs]);w=np.array([r['weight'] for r in regs])
        qe=np.array([np.mean(q[a:b+1]) for a,b in zip(ticks[:-1],ticks[1:])]);dt=np.diff(ticks)/fs
        eff=np.sum(qe*dt)
        if eff<=0:continue
        count=float(60*np.sum(qe*.5*(w[:-1]+w[1:]))/eff)
        # Joint optical interval and lobe-count estimate; motion quality is
        # represented only by continuous reliable duration weighting.
        s=float(d.get('score',0));wc=float(np.mean(q[start:end]))
        windows.append(dict(start=start/fs,end=end/fs,rate=rate,count=count,quality=wc,s=s,eff=float(eff),
           paired=d.get('paired',0),direct=d.get('direct_matches',0),spec=d.get('spectral_support',0),ac=d.get('autocorrelation',0)))
    return windows

def refine_local(base,windows,params):
    r=base.copy()
    if r.get('candidate_bpm') is not None:return r
    eligible=[v for v in windows if v['s']>=params['score'] and v['eff']>=params['duration'] and abs(v['rate']-v['count'])<=max(10,.18*v['rate']) and v['direct']>=4 and v['paired']>=3]
    pairs=[]
    for i,a in enumerate(eligible):
        for b in eligible[i+1:]:
            if abs(a['start']-b['start'])>=3.0 and abs(a['rate']-b['rate'])<=10:
                pairs.append((a,b))
    if not pairs:return r
    a,b=max(pairs,key=lambda q:(q[0]['s']*q[0]['quality']+q[1]['s']*q[1]['quality']))
    rates=[.85*v['rate']+.15*v['count'] for v in (a,b)]
    weights=[v['eff']*v['s'] for v in (a,b)]
    est=float(np.average(rates,weights=weights))
    if not 36<=est<=180:return r
    r.update(candidate_bpm=int(5*round(est/5)),support='weak',reason='local_consensus',local_windows=[a,b],arbitration='local')
    return r
