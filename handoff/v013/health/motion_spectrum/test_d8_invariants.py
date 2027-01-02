"""D8 invariants: no graph, no missing beat fabrication, no raw mutation."""
import numpy as np
from wrist_integrated_d5 import prepare
from wrist_statistical_count_d8 import features,evaluate_count
from test_integrated_d5 import make
from wrist_event_density_d8b import event_features,evaluate_events
from wrist_count_consensus_d8c import combine
rng=np.random.default_rng(74181)
o,a,fs,t=make('regular',rng);copy=o.copy();f=prepare(o,a,fs)
# Period graph is deliberately absent. Count primary must remain functional.
for k in ('edges','eamp','m','compat','ticks','w0','paired','d3'):f.pop(k,None)
g=features(f,local=True);r=evaluate_count(g,threshold=0)
assert r['statistical_bpm'] is not None and r['weighted_count']>0
assert abs(r['global_count_bpm']-60*r['weighted_count']/r['effective_s'])<1e-8
assert len(r['lobe_ticks'])==r['observed_lobes']==len(r['lobe_weights'])
assert np.all((np.array(r['lobe_weights'])>=0)&(np.array(r['lobe_weights'])<=2))
e=evaluate_events(event_features(f,True),threshold=0)
assert e['statistical_bpm'] is not None
assert abs(e['global_count_bpm']-60*e['weighted_count']/e['effective_s'])<1e-8
assert len(e['event_ticks'])==e['observed_events']
assert all(0<=x<=1 for x in e['event_weights'])
c=combine(r,e,minimum=0.,tolerance=1.,range_limit=100.)
assert c['research_only']
assert np.array_equal(o,copy)
for k in ('contact','saturation'):
 o,a,fs,_=make(k,rng);r=evaluate_count(features(prepare(o,a,fs)),threshold=0)
 assert r['candidate_bpm'] is None
print('D8 count identity, graph independence, observed weights, immutable raw, hard contact/saturation passed')
