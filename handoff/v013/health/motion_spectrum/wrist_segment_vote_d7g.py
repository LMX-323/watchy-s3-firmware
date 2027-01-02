"""D7g: independent contiguous subwindow agreement. No peak stitching."""
import numpy as np
from wrist_integrated_d5 import prepare, prepare_waveform, evaluate
from wrist_integrated_d5b import LOCKED_D5, LOCKED_D5B, refine
from wrist_local_consensus_d7 import baseline

def segment_vote(f,acc):
    b=baseline(f)
    if not f.get('data_valid') or f['n']<620 or b.get('support')=='higher':return b
    n=f['n'];fs=f['fs'];off=f['segment_offset']
    a=np.asarray(acc,float)[off:off+n]
    local=[]
    for ix in np.array_split(np.arange(n),2):
        sl=slice(ix[0],ix[-1]+1)
        g=prepare_waveform(f['d3'],f['x'][sl],f['y'][sl],f['pred'][sl],a[sl],fs,off+int(ix[0]))
        cfg=dict(LOCKED_D5);cfg['threshold']=.22
        r=evaluate(g,**cfg)
        # Require sufficiently long actual peak chains in both halves.
        if (r.get('candidate_bpm') is None or r.get('direct_matches',0)<3 or r.get('paired',0)<4
            or r.get('coverage',0)<.52 or r.get('spectrum',0)<.08):return b
        local.append(r)
    r1,r2=local
    c1=r1['interval_rate'];c2=r2['interval_rate']
    if abs(c1-c2)>max(7,.10*(c1+c2)/2):return b
    weights=[r['interval_eff_s']*r['score'] for r in local]
    out=float(np.average([c1,c2],weights=weights));i=np.argmin(abs(f['bpms']-out))
    # Retain an independent whole-window optical recurrence floor.
    if f['spec'][i]<.10 or f['ac'][i]<.10:return b
    if b.get('candidate_bpm') is not None and abs(b['candidate_bpm']-out)<=8:return b
    b.update(candidate_bpm=int(5*round(out/5)),reason='disjoint_window_consensus',support='weak',
             subwindow_candidates=[c1,c2],subwindow_scores=[r1['score'],r2['score']],research_only=True)
    return b

def analyze(o,a,fs=50.):
    f=prepare(o,a,fs)
    return segment_vote(f,a)
