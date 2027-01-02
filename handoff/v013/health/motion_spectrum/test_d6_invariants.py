import numpy as np
from test_integrated_d5 import make
from wrist_integrated_d5 import prepare
from wrist_peak_confidence_d6 import features,peak_weights,reweight,analyze,relative_weights
from wrist_peak_phase_d6c import phase_evidence,analyze as phase_analyze

# Test the actual graph transformation on controlled event evidence.
f=dict(ticks=np.array([10,25,60]),paired=np.array([True,False,True]),fs=50.,w0=np.ones(3),edges=np.array([[0,1,.3],[0,2,1.],[1,2,.7]]),eamp=np.array([1.,.75,1.]),regions={'regions':[{ 'peak':25,'weight':1.6,'extra':.6}]})
v=np.array([[1,1,1,0,1],[.2,.1,.4,.8,.2],[1,1,1,0,1]])
p=peak_weights(f,v,1.,.8)
assert 0<p[1]<.5 and p[0]==p[2]==1
g=reweight(f,p)
assert g['eamp'][1]>.75 and g['eamp'][0]<1 and g['eamp'][2]<1
assert g['regions']['regions'][0]['weight']<1 and f['regions']['regions'][0]['weight']==1.6
assert np.array_equal(g['edges'],f['edges']) and np.array_equal(f['w0'],np.ones(3))
assert np.allclose(reweight(f,np.ones(3))['eamp'],f['eamp'])
rp=relative_weights(f,v);assert rp[1]<rp[0] and rp[0]==rp[2]

rng=np.random.default_rng(11437);opt,acc,fs,true=make('regular',rng);raw=opt.tobytes();rawa=acc.tobytes()
result=analyze(opt,acc,fs);assert opt.tobytes()==raw and acc.tobytes()==rawa and result['research_only']
f=prepare(opt,acc,fs);p=peak_weights(f,features(f));assert np.all(np.isfinite(p)) and np.all((p>=.10)&(p<=1))
e=phase_evidence(f)
if e is not None:assert set(e['used']).issubset(set(e['ticks']))
assert phase_analyze(opt,acc,fs)['research_only'] and opt.tobytes()==raw and acc.tobytes()==rawa
for bad in (300,262143):
    o=opt.copy();o[300:320]=bad;assert analyze(o,acc,fs)['candidate_bpm'] is None
print('D6 invariants: suspect peak downweighted, easier skip, original graph/raw immutable, contact and saturation reject')
