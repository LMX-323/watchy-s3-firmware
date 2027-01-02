"""D6: tune on old dev + independent contaminated synthetic dev; evaluate fresh seed.

No personal recordings or target-specific expected HR are included.
"""
from pathlib import Path
import sys, json, pickle, itertools
import numpy as np
from test_integrated_d5 import make, pulse, metrics, objective, cache, POS, NEG
from wrist_integrated_d5 import prepare,evaluate
from wrist_integrated_d5b import refine,LOCKED_D5,LOCKED_D5B
from wrist_peak_confidence_d6 import candidate,features,peak_weights,reweight

KINDS=('sparse_motion','single_channel','broad_shoulders','weak_variable','artifact_train','random_double','pure_motion','pressure_only')

def contaminated(kind,rng):
    positive=kind in KINDS[:4]
    original='variable_weak' if kind=='weak_variable' else 'regular' if positive else 'pure_motion' if kind=='pure_motion' else 'pressure_only' if kind=='pressure_only' else 'colored_noise'
    o,a,fs,truth=make(original,rng);t=np.arange(len(o))/fs
    if kind in ('pure_motion','pressure_only'):return o,a,fs,truth
    places=rng.uniform(.45,12.2,rng.integers(4,13))
    if kind=='artifact_train':
        places=np.arange(.5,12.5,rng.uniform(.48,.92));places+=rng.normal(0,.10,len(places))
    x=np.zeros((len(o),2));motion=np.zeros(len(o))
    for at in places:
        amp=rng.uniform(.012,.080);w=rng.uniform(.04,.16)
        pp=pulse(t,at,w,rng.uniform(.75,1.6))
        if kind in ('random_double','broad_shoulders'):pp=pp+.7*pulse(t,at+rng.uniform(.14,.30),w*1.2)
        if kind=='single_channel':
            ch=int(rng.integers(2));x[:,ch]+=amp*pp;x[:,1-ch]+=amp*.07*pp
        else:
            x[:,0]+=amp*pp;x[:,1]+=amp*rng.uniform(.35,1.4)*pulse(t,at+rng.uniform(-.12,.10),w)
        if kind in ('sparse_motion','weak_variable','artifact_train'):motion+=rng.uniform(20,200)*pp
    o=o*(1+x/100);a=a+np.c_[motion,-.7*motion,.35*motion]
    return o,a,fs,truth

def contaminated_cache(seed,n,path):
    if path.exists():
        with path.open('rb') as s:return pickle.load(s)
    rng=np.random.default_rng(seed);d=[]
    for kind in KINDS:
        for i in range(n):
            o,a,fs,t=contaminated(kind,rng);raw=o.tobytes();f=prepare(o,a,fs);assert raw==o.tobytes();d.append((kind,i,t,f))
        print('prepared targeted',seed,kind,flush=True)
    with path.open('wb') as s:pickle.dump(d,s)
    return d

def prepare_rows(data):
    return [(k,i,t,f,features(f),refine(f,evaluate(f,**LOCKED_D5),LOCKED_D5,LOCKED_D5B)) for k,i,t,f in data]

def base(rows):return [(k,i,t,b) for k,i,t,f,v,b in rows]
def run(rows,p):return [(k,i,t,candidate(f,v,**p)) for k,i,t,f,v,b in rows]
def dump(path,v):path.write_text(json.dumps(v,indent=2,default=lambda x:x.item()),encoding='utf8')

def main(path,old):
    path.mkdir(exist_ok=True,parents=True)
    with (old/'dev_features.pkl').open('rb') as s:d0=pickle.load(s)
    d1=contaminated_cache(870311,4,path/'dev_targeted.pkl')
    rows=prepare_rows(d0+d1);print('BASE DEV',metrics(base(rows)),flush=True)
    # Fixed grid; no reference recordings and no holdout data in optimization.
    results=[]
    for softness,motion,threshold in itertools.product((.35,.7,1.),(.0,.8),(.18,.24)):
        p=dict(softness=softness,motion=motion,threshold=threshold,overlap=True)
        r=run(rows,p);m=metrics(r);results.append(dict(config=p,metrics=m,objective=objective(m)))
        print('DEV',p,m,flush=True)
    best=max(results,key=lambda r:(r['objective'],r['metrics']['stronggood'],r['metrics']['good']))
    dump(path/'lock.json',best);print('LOCKED',best,flush=True)
    # Fresh independent targeted and broad synthetic seeds, not used to tune.
    val0=cache(883113,5,4,path/'holdout_general.pkl');val1=contaminated_cache(884377,6,path/'holdout_targeted.pkl')
    v=prepare_rows(val0+val1);b=base(v);rr=run(v,best['config'])
    result=dict(chosen=best,sweep=results,development_baseline=metrics(base(rows)),baseline=metrics(b),candidate=metrics(rr),
        general=dict(baseline=metrics(b[:len(val0)]),candidate=metrics(rr[:len(val0)])),targeted=dict(baseline=metrics(b[len(val0):]),candidate=metrics(rr[len(val0):])),
        by_class={k:dict(baseline=metrics([x for x in b if x[0]==k]),candidate=metrics([x for x in rr if x[0]==k])) for k in sorted(set(x[0] for x in v))},
        cases=[dict(kind=k,idx=i,truth=t,baseline=old,candidate=new) for (k,i,t,old),(_,_,_,new) in zip(b,rr)])
    dump(path/'summary.json',result);print('HOLDOUT',result['baseline'],result['candidate'],flush=True);print('GENERAL',result['general'],'TARGETED',result['targeted'],flush=True)

if __name__=='__main__':main(Path(sys.argv[1]),Path(sys.argv[2]))
