"""D8c: agreement of two period-free count estimators.
No clinical interpretation: interval is a descriptive heuristic, not a CI.
"""
import numpy as np
def combine(a,b,minimum=.70,tolerance=.22,range_limit=40.):
    r=dict(candidate_bpm=None,statistical_bpm=None,descriptive_range=None,support='none',research_only=True,reason='unavailable')
    x=a.get('statistical_bpm');y=b.get('statistical_bpm')
    if x is None or y is None:return r
    qa=a.get('quality',0);qb=b.get('quality',0)
    weights=[max(.1,qa),max(.1,qb)]
    center=float(np.average([x,y],weights=weights))
    local=a.get('local_count_bpm',[])+b.get('local_count_bpm',[])
    med=float(np.median(local)) if local else center
    spread=float(np.median(abs(np.array(local)-med))) if local else 0
    # Descriptive range reflects count quantization, observed block spread
    # and disagreement. It is not a calibrated confidence interval.
    exposure=min(a.get('effective_s',0),b.get('effective_s',0))
    half=max(8.,60/max(1.,exposure),abs(x-y)*.6,.70*spread)
    lo=max(35.,5*np.floor((center-half)/5));hi=min(185.,5*np.ceil((center+half)/5))
    r.update(statistical_bpm=center,lobe_bpm=x,event_bpm=y,quality=(qa+qb)/2,
             count_disagreement=abs(x-y),effective_s=exposure,
             descriptive_range=[lo,hi] if lo<=hi else None)
    # No positive inference when either count lacks basic optical evidence.
    # The range above is retained for research diagnostics only.
    if (a.get('candidate_bpm') is None or b.get('candidate_bpm') is None or exposure<3.5):
        r['reason']='insufficient_optical_evidence';return r
    if r['quality']<minimum:r['reason']='low_count_confidence';return r
    if abs(x-y)>max(8.,tolerance*center) or 2*half>range_limit:r['reason']='count_disagreement';return r
    if not 35<=center<=185:r['reason']='outside_count_range';return r
    r.update(candidate_bpm=int(5*round(center/5)),support='weak',reason='two_count_consensus')
    return r
LOCKED=dict(minimum=.70,tolerance=.22,range_limit=40.)
