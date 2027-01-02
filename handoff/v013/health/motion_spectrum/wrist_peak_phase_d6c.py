"""D6c: weighted observed-event phase/spacing evidence as an alternate to D5b.

Each candidate contributes continuously according to credibility and phase.
At most one observed event contributes per candidate cycle. Empty slots never
become pulses or output data. This is not a clinical HR result.
"""
import numpy as np
from wrist_integrated_d5 import evaluate,prepare
from wrist_integrated_d5b import LOCKED_D5,LOCKED_D5B,refine
from wrist_peak_confidence_d6 import features,relative_weights

def phase_evidence(f,feat=None):
    if not f.get('data_valid') or len(f['ticks'])<5 or sum(f['paired'])<3:return None
    if feat is None:feat=features(f)
    p=relative_weights(f,feat,1.,.8,.90)
    t=f['ticks']/f['fs'];span=t[-1]-t[0];n=len(t)
    # Absolute dual-channel and local motion/morphology support remain in the
    # effective evidence. Only event confidence uses relative normalization.
    q=(.40+.60*f['morph'])*np.exp(-1.6*f['mo']**2)
    w=p*f['w0']*q[f['ticks']];scores=[];fitted=[]
    for k,T in enumerate(f['Ts']):
        # For each observed anchor, score the nearest phase slots. Only the
        # strongest actual observation in any slot counts, avoiding double
        # counting a false shoulder or an overlapped cluster.
        z=(t[None,:]-t[:,None])/T;slots=np.rint(z).astype(int)
        ev=w[None,:]*np.exp(-.5*((z-slots)/.18)**2)
        best=(-1,None)
        for s,e in zip(slots,ev):
            idx=[]
            for slot in np.unique(s):
                jj=np.flatnonzero(s==slot);idx.append(jj[np.argmax(e[jj])])
            idx=np.array(idx);idx=idx[e[idx]>=.18]
            if len(idx)<4:continue
            cover=(t[idx[-1]]-t[idx[0]])/max(span,1e-9)
            if cover<.4:continue
            weights=e[idx];occupancy=min(1,float(weights.sum()/max(span/T+1,1)))
            retention=min(1,float(weights.sum()/max(w.sum(),1e-9)))
            direct=np.sum(np.diff(s[idx])==1)
            paired=sum(f['paired'][idx]);
            if paired<3 or direct<3:continue
            sc=occupancy*(.40+.60*retention)*np.sqrt(cover)*min(1,direct/5)*min(1,paired/4)
            sc*=.62+.23*min(1,f['spec'][k])+.15*max(0,f['ac'][k])
            if sc>best[0]:best=(sc,(idx,direct,cover,retention,paired))
        scores.append(max(0,best[0]));fitted.append(best[1])
    v=np.array(scores);k=int(np.argmax(v));k2=next((j for j in np.argsort(v)[::-1] if abs(f['bpms'][j]-f['bpms'][k])>=12),None)
    if fitted[k] is None:return None
    idx,direct,cover,retention,paired=fitted[k]
    return dict(scores=v,bpm=float(f['bpms'][k]),score=float(v[k]),ratio=float(v[k2]/max(v[k],1e-9)) if k2 is not None else 0.,
                ac=float(f['ac'][k]),spec=float(f['spec'][k]),direct=int(direct),coverage=float(cover),retention=float(retention),paired=int(paired),
                weights=p.tolist(),ticks=f['ticks'].tolist(),used=f['ticks'][idx].tolist())

def arbitrate(f,b,e,minimum=.25,margin=1.20,require=.80,recover=True):
    r=b.copy();r['phase_used']=False
    if e is None:return r
    r.update(phase_score=e['score'],phase_bpm=e['bpm'],phase_ratio=e['ratio'],phase_ac=e['ac'],phase_spec=e['spec'],peak_confidence=e['weights'],peak_ticks=e['ticks'],phase_peaks=e['used'])
    if e['score']<minimum or e['ratio']>require or e['coverage']<.55 or e['ac']<.10 or e['spec']<.05:return r
    old=b.get('candidate_bpm');new=int(5*round(e['bpm']/5))
    if old is None:
        if not recover:return r
    else:
        if abs(new-old)<=8:return r
        # Do not replace a higher-evidence baseline candidate with an alternate
        # on this limited evidence. Compare phase at both hypotheses, not HR priors.
        if b.get('support')=='higher':return r
        oldscore=float(np.max(e['scores'][abs(f['bpms']-old)<=5],initial=0))
        if e['score']<margin*max(oldscore,1e-9):return r
    r.update(candidate_bpm=new,support='weak',reason='weighted_phase_hypothesis',phase_used=True,research_only=True)
    return r

LOCKED_D6C=dict(minimum=.36,margin=1.15,require=.76,recover=False)
def analyze(opt,acc,fs=50.):
    f=prepare(opt,acc,fs);b=refine(f,evaluate(f,**LOCKED_D5),LOCKED_D5,LOCKED_D5B)
    return arbitrate(f,b,phase_evidence(f),**LOCKED_D6C)
