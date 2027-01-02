"""D5 synthetic suite: independent development and locked evaluation seeds.
No actual patient recordings. Negative pressure-only oscillations intentionally
mimic physiology and cannot necessarily be distinguished without other sensors.
"""
from pathlib import Path
import sys,json,itertools,pickle
import numpy as np
from scipy import signal
from wrist_integrated_d5 import prepare,evaluate

POS=('regular','linear_motion','nonlinear_motion','bursts','overlap','variable_weak')
NEG=('pure_motion','colored_noise','impulses','contact','saturation','pressure_only')
def pulse(t,c,w,skew=1.35,exponent=2.1):
    return np.exp(-.5*abs((t-c)/np.where(t<c,w,w*skew))**exponent)
def make(kind,rng):
    fs=50.;n=650;t=np.arange(n)/fs
    nominal=rng.uniform(47,145);period=60/nominal
    if kind=='overlap':period=rng.uniform(.67,1.0)
    times=[rng.uniform(.30,.60)]
    while times[-1]<12.5:
        k=len(times)
        if kind=='overlap':dt=(rng.uniform(.32,.53) if k%2 else max(.55,2*period-.40)+rng.normal(0,.025))
        elif kind=='variable_weak':dt=max(.34,period*(1+.14*np.sin(.7*k)+rng.normal(0,.08)))
        else:dt=max(.34,period*(1+rng.normal(0,.025)))
        times.append(times[-1]+dt)
    centers=np.array([v for v in times if v<=12.5])
    true=60*(len(centers)-1)/(centers[-1]-centers[0])
    base=np.zeros(n)
    amp=rng.uniform(.014,.055) if kind!='variable_weak' else rng.uniform(.005,.018)
    for i,c in enumerate(centers):
        width=rng.uniform(.085,.16) if kind!='overlap' else rng.uniform(.14,.24)
        width=min(width,.30*period) if kind!='overlap' else width
        a=amp*rng.uniform(.60,1.45)
        if kind=='variable_weak' and i%5==2:a*=.15
        base+=a*pulse(t,c,width,rng.uniform(1.1,1.5),rng.uniform(1.8,2.3))
        if i%3==0 and kind!='overlap':base+=a*rng.uniform(.05,.32)*pulse(t,c+rng.uniform(.12,.22),width*.5,1.1,2)
    # Vary motion rate, phase, amplitude and coupling independently of HR.
    amp_m=0 if kind=='regular' else rng.uniform(35,300)
    if kind=='pressure_only':amp_m=0
    f=rng.uniform(.65,2.4);phase=2*np.pi*f*t+rng.uniform(0,6.28)
    ax=amp_m*(np.sin(phase)+.22*np.sin(2*np.pi*.65*t))
    ay=amp_m*.7*np.cos(phase+.4);az=amp_m*.45*np.sin(2*np.pi*(f*.83)*t)
    if kind=='bursts':
        env=.20+.80*np.exp(-((t-3.3)/1.5)**2)+1.15*np.exp(-((t-8.6)/1.1)**2)
        ax*=env;ay*=env;az*=env
    acc=np.c_[ax,ay,az+1000]+rng.normal(0,2.0,(n,3))
    linear=.00032*ax+.00018*ay-.00019*az
    nonlin=.0000012*(ax*ay)+.0000008*ax**2
    art=linear+nonlin if kind in ('nonlinear_motion','bursts','pure_motion','variable_weak') else linear
    if kind=='bursts':art*=1+.5*np.sin(2*np.pi*.21*t)
    if kind=='regular':art*=0
    if kind in NEG:base*=0;true=None
    if kind=='colored_noise':
        art=np.convolve(rng.normal(0,.055,n),np.ones(12)/12,mode='same')
    if kind=='impulses':
        art=np.zeros(n)
        for at in rng.uniform(.3,12.4,19):art+=rng.uniform(-.12,.12)*np.exp(-((t-at)/rng.uniform(.035,.11))**2)
    if kind=='pressure_only':art=.025*np.sin(2*np.pi*(nominal/60)*t)
    delay=rng.uniform(-.018,.018);pulse_ir=np.interp(t-delay,t,base)
    noise=rng.uniform(.0007,.0035)
    v=np.c_[base+art+rng.uniform(-.004,.004)*(t-6)/6,pulse_ir*rng.uniform(.85,1.45)+art*rng.uniform(.82,1.22)]
    v+=rng.normal(0,noise,v.shape)
    opt=(1+v/100)*np.array([106000,154000])
    if kind=='contact':opt[n//2:n//2+20]=300
    if kind=='saturation':opt[n//2:n//2+20]=262143
    return opt,acc,fs,true

def cache(seed,per_pos,per_neg,path):
    if path.exists():
        with path.open('rb') as f:return pickle.load(f)
    rng=np.random.default_rng(seed);data=[]
    for kind in POS+NEG:
        for i in range(per_pos if kind in POS else per_neg):
            o,a,fs,true=make(kind,rng);raw=o.tobytes()
            d=prepare(o,a,fs);assert o.tobytes()==raw
            data.append((kind,i,true,d))
        print('prepared',seed,kind,flush=True)
    with path.open('wb') as f:pickle.dump(data,f)
    return data

def metrics(rows):
    pos=[v for k,i,t,v in rows if t is not None];pr=[(t,v) for k,i,t,v in rows if t is not None]
    neg=[v for k,i,t,v in rows if t is None and k!='pressure_only'];pressure=[v for k,i,t,v in rows if k=='pressure_only']
    present=lambda v:v.get('candidate_bpm') is not None
    good=sum(present(v) and abs(v['candidate_bpm']-t)<=8 for t,v in pr)
    wrong=sum(present(v) and abs(v['candidate_bpm']-t)>8 for t,v in pr)
    fp=sum(present(v) for v in neg)
    stronggood=sum(present(v) and v.get('support')=='higher' and abs(v['candidate_bpm']-t)<=8 for t,v in pr)
    strongwrong=sum(present(v) and v.get('support')=='higher' and abs(v['candidate_bpm']-t)>8 for t,v in pr)
    strongfp=sum(present(v) and v.get('support')=='higher' for v in neg)
    mae=float(np.mean([abs(v['candidate_bpm']-t) for t,v in pr if present(v)])) if good+wrong else None
    return dict(pos=len(pos),good=good,wrong=wrong,none=len(pos)-good-wrong,neg=len(neg),false=fp,
        stronggood=stronggood,strongwrong=strongwrong,strongfalse=strongfp,pressure=len(pressure),pressure_candidates=sum(present(v) for v in pressure),pressure_higher=sum(v.get('support')=='higher' for v in pressure),mae=mae)

def run(data,cfg):
    return [(k,i,t,evaluate(f,**cfg)) for k,i,t,f in data]
def objective(m):
    # Discourage wrong values and false candidates more than abstention.
    return m['good']-1.6*m['wrong']-1.3*m['false']+.25*m['stronggood']-1.75*m['strongwrong']-2.5*m['strongfalse']
def baseline(data):
    rows=[]
    for k,i,t,f in data:
        d=f.get('d3',{});rows.append((k,i,t,d))
    return metrics(rows)
def sweep(data,params):
    results=[]
    for strength,blend in params:
        loose=run(data,dict(strength=strength,blend=blend,threshold=.10,support_threshold=.35))
        # Threshold is evaluated on the exact same candidates. No new fitting
        # or repeated expensive motion/overlap preprocessing.
        for threshold,support in itertools.product((.14,.18,.22,.26),(.30,.36,.42)):
            rows=[]
            for k,i,t,v in loose:
                r=v.copy()
                if r.get('score',0)<threshold:r['candidate_bpm']=None;r['support']='none'
                elif r.get('candidate_bpm') is not None:
                    higher=(r.get('score',0)>=support and r.get('spectrum',0)>=.10 and r.get('autocorrelation',0)>=.28 and r.get('direct_matches',0)>=5 and r.get('interval_eff_s',0)>=4 and r.get('agreement') and r.get('reason')=='consistent_statistics')
                    r['support']='higher' if higher else 'weak'
                rows.append((k,i,t,r))
            mm=metrics(rows);cfg=dict(strength=strength,blend=blend,threshold=threshold,support_threshold=support)
            results.append(dict(config=cfg,metrics=mm,objective=objective(mm)))
        print('sweep',strength,blend,flush=True)
    return sorted(results,key=lambda r:(r['objective'],r['metrics']['stronggood'],r['metrics']['good']),reverse=True)
def main(path):
    path.mkdir(exist_ok=True,parents=True)
    dev=cache(41073,6,5,path/'dev_features.pkl')
    print('D3 development baseline',baseline(dev),flush=True)
    a=sweep(dev,list(itertools.product((0.,.8,1.6),(0.,.25,.50))))
    best=a[0]['config'];print('ROUND1 BEST',a[0],flush=True)
    # Second round: narrower bracket around first-round weights. Still using
    # development data only. Pressure-only does not enter tuning objective.
    strengths=sorted(set(round(max(0,best['strength']+v),2) for v in (-.35,0,.35)))
    blends=sorted(set(round(np.clip(best['blend']+v,0,.65),2) for v in (-.12,0,.12)))
    b=sweep(dev,[(s,z) for s,z in itertools.product(strengths,blends) if (s,z) not in list(itertools.product((0.,.8,1.6),(0.,.25,.50)))])
    chosen=max(a+b,key=lambda r:(r['objective'],r['metrics']['stronggood'],r['metrics']['good']))
    print('LOCKED',chosen,flush=True);(path/'locked_config.json').write_text(json.dumps(chosen,indent=2,default=lambda x:x.item()))
    # Independent seed not used in either parameter selection round.
    val=cache(695103,8,6,path/'holdout_features.pkl')
    vd=run(val,chosen['config']);res=dict(round1=a,round2=b,chosen=chosen,holdout=metrics(vd),d3_holdout=baseline(val),
      by_class={k:metrics([v for v in vd if v[0]==k]) for k in POS+NEG},
      cases=[dict(kind=k,idx=i,truth=t,**r) for k,i,t,r in vd])
    (path/'sweep_summary.json').write_text(json.dumps(res,indent=2,default=lambda x:x.item()),encoding='utf8')
    print('HOLDOUT',res['holdout'],'D3',res['d3_holdout'],flush=True);print('BY CLASS',res['by_class'],flush=True)
if __name__=='__main__':main(Path(sys.argv[1]))
