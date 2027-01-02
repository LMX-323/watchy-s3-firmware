"""Frozen D8 research configurations; none promoted to firmware.
No private or ECG reference labels are used by the inference code.
"""
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline
from wrist_statistical_count_d8 import features,evaluate_count
from wrist_event_density_d8b import event_features,evaluate_events
from wrist_count_consensus_d8c import combine

A=dict(motion_strength=2.4,cred_strength=.4,overlap_gamma=.45,threshold=.72,activity_floor=.3,median_blend=.2,spectral_weight=.12)
B=dict(motion_strength=2.4,cred_strength=.5,threshold=.78,activity_floor=.3,median_blend=.2,shape_repeat=.15,spectral_weight=.12,lobe_mix=0.)
C=dict(minimum=.78,tolerance=.12,range_limit=30.)
D=dict(motion_strength=2.4,cred_strength=.15,threshold=.78,activity_floor=.3,median_blend=.2,shape_repeat=.15,spectral_weight=.12,lobe_mix=0.,weak_weight=1.2)

def analyze(o,a,fs=50.):
 f=prepare(o,a,fs);ga=features(f,True);gb=event_features(f,True);gd=event_features(f,True,True)
 va=evaluate_count(ga,**A);vb=evaluate_events(gb,**B);vd=evaluate_events(gd,**D)
 ua=evaluate_count(ga,**dict(A,threshold=0.));ub=evaluate_events(gb,**dict(B,threshold=0.));ud=evaluate_events(gd,**dict(D,threshold=0.))
 return dict(D5b=baseline(f),D8a=va,D8b=vb,D8c=combine(ua,ub,**C),D8d=vd,loose_a=ua,loose_b=ub,loose_d=ud)
