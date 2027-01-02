import numpy as np
from wrist_fuzzy_period import analyze
rng=np.random.default_rng(20270102)
# More adversarial false positives: nonlinear optical artifact, loose repetitive
# pressure changes invisible to accelerometer, motion/pulse-frequency coincidence.
for kind in ('nonlinear','impulses','pressure_only','colored_noise','half_jumps'):
    passed=0; higher=0
    for i in range(20):
        fs=50.;n=650;t=np.arange(n)/fs;freq=.75+.055*i
        ax=140*np.sin(2*np.pi*freq*t);ay=70*np.cos(2*np.pi*freq*t);az=30*np.sin(2*np.pi*1.6*t)
        acc=np.c_[ax,ay,az+1000]+rng.normal(0,1.5,(n,3))
        if kind=='nonlinear': wave=.000002*ax**2+.0002*ax
        elif kind=='impulses':
            wave=np.zeros(n)
            for k in rng.integers(10,n-10,20):wave+=rng.uniform(-.15,.15)*np.exp(-((np.arange(n)-k)/4)**2)
        elif kind=='pressure_only':
            acc=rng.normal(0,1.5,(n,3))+[0,0,1000];wave=.024*np.sin(2*np.pi*freq*t)
        elif kind=='colored_noise':
            wave=np.convolve(rng.normal(0,.05,n),np.ones(15)/15,mode='same')
        else:wave=.015*np.sin(2*np.pi*(freq+.4*(t>6))*t);wave[t>6]+=.3
        v=np.c_[wave,1.1*wave]+rng.normal(0,.0015,(n,2))
        d=analyze((1+v/100)*[106000,154000],acc,fs);passed+=int(d['candidate_bpm'] is not None);higher+=int(d.get('support')=='higher')
    print(kind,passed,'/20 loose candidates; higher optical support',higher)
