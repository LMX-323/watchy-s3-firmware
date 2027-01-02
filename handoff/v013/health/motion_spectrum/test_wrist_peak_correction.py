"""Synthetic regression for wrist peak correction D. No personal data."""
import numpy as np
from wrist_peak_correction import analyze
rng=np.random.default_rng(1979)
def make(hr=72,motion=0,noise=.001,pulse=.024,kind='valid',n=650):
    fs=50.;t=np.arange(n)/fs;f=hr/60
    # Contact light variations and movements independent of the pulse.
    mm=1.75 if abs(f-1.75)>.35 else .85
    ax=motion*(np.sin(2*np.pi*mm*t)+.21*np.sin(2*np.pi*.71*t))
    ay=motion*.68*np.sin(2*np.pi*(mm+.08)*t+.8)
    az=motion*.45*np.sin(2*np.pi*2.2*t+1.3)
    acc=np.c_[ax,ay,az+1000]+rng.normal(0,1.2,(n,3))
    artifact=.00040*ax+.00023*ay-.00017*az
    # Irregular amplitude and occasional tall real pulses; true timing stays invariant.
    env=1+.32*np.sin(2*np.pi*.18*t)
    env+=.9*np.exp(-((t-6)/.7)**2)
    wave=pulse*env*(np.sin(2*np.pi*f*t)+.23*np.sin(4*np.pi*f*t-.7))
    if kind=='pure_motion':wave*=0
    if kind=='overlap':
        acc[:,0]=motion*np.sin(2*np.pi*f*t)
        artifact=.00048*acc[:,0]
        wave*=0
    if kind=='noise':
        wave*=0;noise=.011;artifact*=0
    if kind=='flat':
        wave*=0;artifact*=0;noise=0
    p=np.c_[wave+artifact,1.25*wave+1.15*artifact]+rng.normal(0,noise,(n,2))
    opt=(1+p/100)*[106000,154000]
    if kind=='contact':opt[n//2:n//2+10]=100
    if kind=='step':opt[n//2:]*=1.12
    if kind=='saturation':opt[n//2:]=262143
    return opt,acc,fs
def test():
    cases=[]
    for hr in (48,60,72,90,108,132,156):
        for motion in (0,20,80,150):
            for q in range(3):
                opt,a,fs=make(hr,motion,noise=.0015,pulse=.024)
                d=analyze(opt,a,fs);cases.append((hr,motion,d))
    positives=sum(d['valid'] and abs(d['bpm']-hr)<=8 for hr,m,d in cases)
    wrong=sum(d['valid'] and abs(d['bpm']-hr)>8 for hr,m,d in cases)
    print('positive',positives,'of',len(cases),'wrong',wrong)
    for m in (0,20,80,150):
        es=[d for hr,mo,d in cases if mo==m]; print('motion',m,'passed',sum(d['valid'] for d in es),'reason', {r:sum(d['reason']==r for d in es) for r in set(d['reason'] for d in es)})
    negatives=[]
    for kind in ('pure_motion','overlap','noise','flat','contact','step','saturation'):
        for i in range(12):
            opt,a,fs=make(60+i*4,120 if kind in ('pure_motion','overlap') else 0,kind=kind)
            d=analyze(opt,a,fs);negatives.append((kind,d))
        print(kind,'false accept',sum(d['valid'] for k,d in negatives if k==kind))
    print('negative',sum(not d['valid'] for _,d in negatives),'of',len(negatives))
    assert wrong==0 and positives>=.75*len(cases) and not any(d['valid'] for _,d in negatives)
if __name__=='__main__':test()
