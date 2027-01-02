import numpy as np
from wrist_integrated_d5 import weighted_counts,reliability
from wrist_integrated_d5b import analyze
from test_integrated_d5 import make
# Perfect one-second lobe spacing, arbitrarily uneven reliability across time.
f=dict(fs=50.,regions=dict(regions=[dict(peak=i*50,weight=1.) for i in range(10)]))
q=np.r_[np.full(200,.12),np.ones(251)]
r=weighted_counts(f,q)
assert abs(r['count']-60)<1e-9
# Constant 1.6 fractional weight gives 96, independent of the same time weights.
f['regions']['regions']=[dict(peak=i*50,weight=1.6) for i in range(10)]
r=weighted_counts(f,q);assert abs(r['count']-96)<1e-9
rng=np.random.default_rng(167);o,a,fs,t=make('regular',rng);b=o.tobytes();out=analyze(o,a,fs);assert o.tobytes()==b
o[300:320]=262143;assert analyze(o,a,fs)['candidate_bpm'] is None
print('weighted duration invariance, immutable source, saturation rejection passed')
